#!/usr/bin/env python3
"""
Watch a Lichess bot's games live and compare its moves with Stockfish.

Stockfish runs online, not on this computer:
  1. Lichess cloud eval (deep Stockfish, only for positions Lichess has stored)
  2. stockfish.online (free online Stockfish, depth 15) for every other position
  3. chess-api.com as a last resort

The bot's own eval is optional: point --log at the lichess-bot log file
(run lichess-bot with -v so the UCI "info" lines are logged).

Usage:
  pip install chess
  python tools/lichess_compare.py <bot_username>
  python tools/lichess_compare.py <bot_username> --log ~/lichess-bot/lichess_bot_auto_logs/recent.log
  python tools/lichess_compare.py <bot_username> --game <gameId>     # one specific game

Press Ctrl+C to stop; the totals are printed and every move is saved to the CSV file.
"""
import argparse, collections, csv, json, os, re, sys, threading, time
import urllib.parse, urllib.request, urllib.error

import chess

UA = {"User-Agent": "engine-compare-script"}
MATE = 100000


# ---------------------------------------------------------------- HTTP helpers
def http_json(url, data=None, timeout=30, headers=None):
    h = dict(UA, Accept="application/json")
    if headers: h.update(headers)
    body = None
    if data is not None:
        body = json.dumps(data).encode()
        h["Content-Type"] = "application/json"
    req = urllib.request.Request(url, data=body, headers=h)
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return json.loads(r.read().decode())


def stream_ndjson(url):
    req = urllib.request.Request(url, headers=dict(UA, Accept="application/x-ndjson"))
    with urllib.request.urlopen(req, timeout=120) as r:
        for raw in r:
            line = raw.decode().strip()
            if line:
                yield json.loads(line)


# ---------------------------------------------------------------- Stockfish (online)
_sf_cache = {}

def stockfish(board, depth):
    """Returns (best_uci, white_pov_score, depth, source) or None. Mate = +-MATE."""
    fen = board.fen()
    if fen in _sf_cache:
        return _sf_cache[fen]
    res = None
    # 1. Lichess cloud eval
    try:
        q = urllib.parse.urlencode({"fen": fen, "multiPv": 1})
        d = http_json("https://lichess.org/api/cloud-eval?" + q, timeout=10)
        pv = d["pvs"][0]
        score = pv["cp"] if "cp" in pv else (MATE if pv["mate"] > 0 else -MATE)
        res = (pv["moves"].split()[0], score, d.get("depth", 0), "lichess")
    except Exception:
        pass
    # 2. stockfish.online (eval is from White's side, depth 15 max)
    if res is None:
        d15 = min(depth, 15)
        for attempt in range(3):
            try:
                q = urllib.parse.urlencode({"fen": fen, "depth": d15})
                d = http_json("https://stockfish.online/api/s/v2.php?" + q, timeout=20)
                if not d.get("success"):
                    break
                if d.get("mate") not in (None, 0):
                    score = MATE if d["mate"] > 0 else -MATE
                else:
                    score = int(round(float(d["evaluation"]) * 100))
                res = (d["bestmove"].split()[1], score, d15, "sf.online")
                break
            except Exception:
                time.sleep(2 * (attempt + 1))
    # 3. chess-api.com (last resort; often slow)
    if res is None:
        try:
            d = http_json("https://chess-api.com/v1", {"fen": fen, "depth": min(depth, 18)}, timeout=15)
            if d.get("mate") not in (None, 0):
                score = MATE if d["mate"] > 0 else -MATE
            else:
                score = int(round(float(d["eval"]) * 100))
            res = (d["move"], score, d.get("depth", depth), "chess-api")
        except Exception:
            pass
    if res is not None:
        _sf_cache[fen] = res
    return res


# ---------------------------------------------------------------- bot log (optional)
INFO_RE = re.compile(r"info .*?\bdepth (\d+).*?\bscore (cp|mate) (-?\d+).*?\bpv (\S+)")

class LogTail(threading.Thread):
    """Follows the lichess-bot log and remembers the latest UCI info lines."""
    def __init__(self, path):
        super().__init__(daemon=True)
        self.path = os.path.expanduser(path)
        self.recent = collections.deque(maxlen=400)   # (time, depth, kind, value, first_pv_move)
        self.lock = threading.Lock()

    def run(self):
        while not os.path.exists(self.path):
            time.sleep(1)
        with open(self.path, "r", errors="replace") as f:
            f.seek(0, os.SEEK_END)
            while True:
                line = f.readline()
                if not line:
                    time.sleep(0.1)
                    if os.path.getsize(self.path) < f.tell():   # log rotated
                        f.seek(0)
                    continue
                m = INFO_RE.search(line)
                if m:
                    with self.lock:
                        self.recent.append((time.time(), int(m[1]), m[2], int(m[3]), m[4]))

    def eval_for(self, move_uci, since):
        """Deepest recent info line whose PV starts with the move played (stm POV)."""
        with self.lock:
            cands = [r for r in self.recent if r[0] >= since - 1 and r[4] == move_uci]
            if not cands:
                cands = [r for r in self.recent if r[0] >= since - 1]
        if not cands:
            return None
        _, depth, kind, val, pv0 = max(cands, key=lambda r: (r[1], r[0]))
        score = val if kind == "cp" else (MATE if val > 0 else -MATE)
        return score, depth, pv0


# ---------------------------------------------------------------- formatting
def fmt(score):
    if score is None: return "  ?  "
    if abs(score) >= MATE: return "  #+ " if score > 0 else "  #- "
    return f"{score/100:+5.2f}"

def san_of(board, uci):
    try: return board.san(chess.Move.from_uci(uci))
    except Exception: return uci


# ---------------------------------------------------------------- game following
def current_game(user):
    d = http_json("https://lichess.org/api/users/status?" +
                  urllib.parse.urlencode({"ids": user, "withGameIds": "true"}), timeout=15)
    return d[0].get("playingId") if d else None


def board_from_export(game_id):
    d = http_json(f"https://lichess.org/game/export/{game_id}?moves=true&clocks=false&evals=false&opening=false",
                  timeout=20)
    b = chess.Board(d["initialFen"]) if d.get("initialFen") else chess.Board()
    for san in d.get("moves", "").split():
        b.push_san(san)
    return b, d


def watch(game_id, user, args, log, writer, stats):
    board, info = board_from_export(game_id)
    players = info.get("players", {})
    wname = players.get("white", {}).get("user", {}).get("name", "?")
    bname = players.get("black", {}).get("user", {}).get("name", "?")
    bot_color = chess.WHITE if wname.lower() == user.lower() else chess.BLACK
    print(f"\n=== {wname} vs {bname}   https://lichess.org/{game_id}   (bot plays "
          f"{'white' if bot_color == chess.WHITE else 'black'})")
    print(f"{'move':>6}  {'played':<8} {'bot eval':>8}  {'SF best':<8} {'SF eval':>7}  {'loss':>5}  agree   [source/depth]")

    turn_start = time.time()
    for msg in stream_ndjson(f"https://lichess.org/api/stream/game/{game_id}"):
        if "lm" not in msg:
            continue
        lm = msg["lm"]
        before = board.copy()
        try:
            mv = chess.Move.from_uci(lm)
            if mv not in board.legal_moves:
                raise ValueError
            # skip messages for moves we already have (the stream repeats the last position)
            if board.move_stack and board.move_stack[-1] == mv and board.board_fen() == msg.get("fen", "").split()[0]:
                continue
            board.push(mv)
        except ValueError:
            board, _ = board_from_export(game_id)        # resync
            turn_start = time.time()
            continue

        mover = before.turn
        if mover == bot_color:
            sf = stockfish(before, args.depth)
            sf_after = stockfish(board, args.depth) if sf else None
            sign = 1 if mover == chess.WHITE else -1          # to mover's POV
            bot = log.eval_for(lm, turn_start) if log else None
            bot_score = bot[0] if bot else None                # already side-to-move POV
            if sf:
                best, sf_score, sf_depth, src = sf
                agree = best == lm
                loss = None
                if sf_after:
                    loss = max(0, sign * sf_score - sign * sf_after[1])
                    if abs(sf_score) >= MATE or abs(sf_after[1]) >= MATE:
                        loss = 0 if agree else None
                stats["moves"] += 1
                stats["agree"] += agree
                if loss is not None:
                    stats["loss_sum"] += min(loss, 1000); stats["loss_n"] += 1
                num = f"{before.fullmove_number}{'.' if mover == chess.WHITE else '...'}"
                pct = 100 * stats["agree"] / stats["moves"]
                print(f"{num:>6}  {san_of(before, lm):<8} {fmt(bot_score):>8}  {san_of(before, best):<8} "
                      f"{fmt(sign * sf_score):>7}  {('' if loss is None else loss):>5}  "
                      f"{'  YES ' if agree else '  no  '}  [{src}/{sf_depth}]   agree {pct:.0f}%")
                writer.writerow([game_id, before.fen(), lm, bot_score, bot[1] if bot else "", best,
                                 sign * sf_score, sf_depth, src, int(agree), "" if loss is None else loss])
            else:
                print(f"{before.fullmove_number:>6}  {san_of(before, lm):<8}  (Stockfish service unavailable)")
        turn_start = time.time()

        if board.is_game_over():
            break
    print(f"=== game over: {board.result()}")


def summary(stats):
    if not stats["moves"]:
        return
    acpl = stats["loss_sum"] / stats["loss_n"] if stats["loss_n"] else 0
    print(f"\nTotal: {stats['moves']} bot moves, agreed with Stockfish on "
          f"{stats['agree']} ({100*stats['agree']/stats['moves']:.1f}%), "
          f"average centipawn loss {acpl:.1f}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("user", help="the bot's Lichess username")
    ap.add_argument("--game", help="watch this game id instead of the bot's current game")
    ap.add_argument("--log", help="lichess-bot log file to read the bot's own eval from")
    ap.add_argument("--depth", type=int, default=15, help="online Stockfish depth (stockfish.online max 15)")
    ap.add_argument("--csv", default="lichess_compare.csv", help="where to save every move")
    args = ap.parse_args()

    log = None
    if args.log:
        log = LogTail(args.log); log.start()

    new = not os.path.exists(args.csv)
    f = open(args.csv, "a", newline="")
    writer = csv.writer(f)
    if new:
        writer.writerow(["game", "fen", "played", "bot_eval_stm", "bot_depth", "sf_best",
                         "sf_eval_mover", "sf_depth", "sf_source", "agree", "cp_loss"])
    stats = collections.Counter()
    seen = set()
    try:
        while True:
            gid = args.game or current_game(args.user)
            if gid and gid not in seen:
                seen.add(gid)
                try:
                    watch(gid, args.user, args, log, writer, stats)
                except (urllib.error.URLError, TimeoutError, ConnectionError) as e:
                    print(f"connection problem ({e}), retrying"); seen.discard(gid)
                f.flush()
                summary(stats)
                if args.game:
                    break
            else:
                time.sleep(5)
    except KeyboardInterrupt:
        pass
    finally:
        f.close()
        summary(stats)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Start, check, stop and send data generation on the Mac.

  tools/datagen.py                     status of the latest batch
  tools/datagen.py status 233-240      status of any batch (one id, a range, or all)
  tools/datagen.py list                every batch on this Mac
  tools/datagen.py check 233-240       read every game: exact counts, broken games

  tools/datagen.py start               new batch: 8 processes, 250000 games tried each
  tools/datagen.py start -p 6 -g 100000 -e versions/datagen_271af61
  tools/datagen.py pause               freeze everything that is running
  tools/datagen.py resume
  tools/datagen.py stop                end it for good (finished games are kept)

  tools/datagen.py send                copy the latest batch to the PC
  tools/datagen.py send 225-240

A stopped batch can't be continued: start makes a new batch with new ids.
"""
import argparse, base64, hashlib, os, re, signal, subprocess, sys, tempfile, time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / "data"
LOGS = DATA / "logs"

PC = "Gargl@desktop-r97om61"
PC_DATA = os.environ.get("DATAGEN_PC_DIR", "C:/Users/Gargl/workspace/chess-engine/data")
SSH_OPTS = ["-o", "BatchMode=yes", "-o", "ConnectTimeout=8"]

BYTES_PER_POS = 4.378   # measured on real files
POS_PER_TRY = 52        # positions per game tried, skipped openings included
PC_IDS = range(301, 1001)  # the PC numbers its files from 301, so the Mac skips these


def data_file(i):
    return DATA / f"gen_{i}.viri"


def size(i):
    return data_file(i).stat().st_size if data_file(i).exists() else 0


def ids_in(folder, ext):
    return {int(m[1]) for p in folder.glob(f"gen_*{ext}")
            if (m := re.fullmatch(r"gen_(\d+)", p.stem))}


def label(ids):
    parts = []
    for i in sorted(ids):
        if parts and i == parts[-1][1] + 1:
            parts[-1][1] = i
        else:
            parts.append([i, i])
    return ", ".join(f"{a}" if a == b else f"{a}-{b}" for a, b in parts)


def batches():
    """Ids whose logs were written within 10 seconds of each other started together."""
    groups = []
    for i in sorted(ids_in(LOGS, ".log")):
        t = (LOGS / f"gen_{i}.log").stat().st_mtime
        if groups and i == groups[-1][-1][0] + 1 and abs(t - groups[-1][-1][1]) < 10:
            groups[-1].append((i, t))
        else:
            groups.append([(i, t)])
    return [[i for i, _ in g] for g in groups]


def pick(which):
    if which == "latest":
        if not batches():
            sys.exit("No batches yet. Start one with: tools/datagen.py start")
        return batches()[-1]
    known = ids_in(DATA, ".viri") | ids_in(LOGS, ".log")
    if which == "all":
        return sorted(known)
    m = re.fullmatch(r"(\d+)(?:-(\d+))?", which)
    if not m:
        sys.exit(f"'{which}' isn't a batch. Use latest, all, 233 or 233-240.")
    ids = [i for i in sorted(known) if int(m[1]) <= i <= int(m[2] or m[1])]
    if not ids:
        sys.exit(f"No files for {which} on this Mac.")
    return ids


def running():
    """{id: process info} for datagen started from this folder."""
    out = subprocess.run(["ps", "-axo", "pid=,stat=,time=,command="],
                         capture_output=True, text=True).stdout
    procs = {}
    for line in out.splitlines():
        m = re.match(r"\s*(\d+)\s+(\S+)\s+(\S+)\s+(\S*datagen\S*) datagen (\d+) (\d+)$", line)
        if m:
            cpu = 0.0
            for part in m[3].replace("-", ":").split(":"):
                cpu = cpu * 60 + float(part)
            procs[int(m[1])] = dict(pid=int(m[1]), paused="T" in m[2], cpu=cpu,
                                    engine=Path(m[4]).name, games=int(m[5]), id=int(m[6]))
    if not procs:
        return {}
    out = subprocess.run(["lsof", "-a", "-d", "cwd", "-p", ",".join(map(str, procs)), "-Fpn"],
                         capture_output=True, text=True).stdout
    here, pid = {}, None
    for line in out.splitlines():
        if line[0] == "p":
            pid = int(line[1:])
        elif line[0] == "n" and pid in procs and line[1:] == str(ROOT):
            here[procs[pid]["id"]] = procs[pid]
    return here


def millions(n):
    return f"{n / 1e6:.1f}M"


# ---------------------------------------------------------------- commands

def cmd_status(a):
    ids, run = pick(a.which), running()
    mine = [run[i] for i in ids if i in run]
    pos = sum(map(size, ids)) / BYTES_PER_POS
    print(f"Batch      {label(ids)}  ({len(ids)} files)")
    print(f"Positions  about {millions(pos)}  ({sum(map(size, ids)) / 1e6:.0f} MB)")
    if not mine:
        print("State      not running (finished or stopped)")
        return
    paused = sum(p["paused"] for p in mine)
    print(f"Engine     {', '.join(sorted({p['engine'] for p in mine}))}")
    print(f"State      {len(mine)} of {len(ids)} running" + (f", {paused} PAUSED" if paused else ""))
    target = sum(p["games"] for p in mine) * POS_PER_TRY
    done = sum(size(p["id"]) for p in mine) / BYTES_PER_POS
    print(f"Progress   {min(100, 100 * done / target):.0f}% of about {millions(target)}")
    # Speed uses CPU time, so pauses and sleep don't count against it.
    cpu = sum(p["cpu"] for p in mine) / len(mine)
    if cpu > 60 and done:
        rate = done / cpu
        print(f"Speed      {millions(rate * 3600)} per hour")
        if not paused:
            end = time.time() + max(0, target - done) / rate
            print(f"Finishes   around {time.strftime('%a %-I:%M %p', time.localtime(end))}")


def cmd_list(a):
    run, seen, total = running(), set(), 0
    groups = batches()
    for g in groups:
        seen.update(g)
    rest = sorted(ids_in(DATA, ".viri") - seen)
    print(f"{'batch':<14}{'started':<18}{'positions':>10}  state")
    for g in ([rest] if rest else []) + groups:
        pos = sum(map(size, g)) / BYTES_PER_POS
        total += pos
        t = "" if g is rest else time.strftime(
            "%b %d %-I:%M %p", time.localtime((LOGS / f"gen_{g[0]}.log").stat().st_mtime))
        n = [run[i] for i in g if i in run]
        state = "" if not n else "paused" if all(p["paused"] for p in n) else "running"
        print(f"{label(g):<14}{t:<18}{millions(pos):>10}  {state}")
    print(f"{'total':<32}{millions(total):>10}")


def scan(b):
    """(games, positions, broken headers, length of the whole games)"""
    i = games = pos = bad = 0
    while i + 32 <= len(b):
        pieces = bin(int.from_bytes(b[i:i + 8], "little")).count("1")
        start = i + 32
        z = b.find(b"\0\0\0\0", start)
        while z != -1 and (z - start) % 4:   # moves are 4 bytes, so the end mark is aligned
            z = b.find(b"\0\0\0\0", z + 1)
        if z == -1:
            break
        bad += not (2 <= pieces <= 32 and b[i + 30] < 3)
        games, pos, i = games + 1, pos + (z - start) // 4, z + 4
    return games, pos, bad, i


def cmd_check(a):
    ids, run = pick(a.which), running()
    games = pos = problems = 0
    for i in ids:
        if not data_file(i).exists():
            print(f"gen_{i}: no data file")
            problems += 1
            continue
        b = data_file(i).read_bytes()
        g, p, bad, end = scan(b)
        games, pos = games + g, pos + p
        if bad:
            print(f"gen_{i}: {bad} broken game headers")
            problems += 1
        if end != len(b) and i not in run:
            print(f"gen_{i}: ends in a half-written game ({len(b) - end} bytes, send leaves it out)")
            problems += 1
    print(f"{label(ids)}: {games:,} games, {pos:,} positions, "
          + (f"{problems} problem(s)" if problems else "no problems"))


def cmd_start(a):
    run = running()
    if run:
        sys.exit(f"{label(run)} is still running. Stop it first, or use resume if it's paused.")
    if a.engine:
        engine = Path(a.engine).resolve()
    else:
        found = sorted((ROOT / "versions").glob("datagen_*"), key=lambda p: p.stat().st_mtime)
        if not found:
            sys.exit("No versions/datagen_* build found. Pass one with -e.")
        engine = found[-1]
    if not os.access(engine, os.X_OK) or "datagen" not in engine.name:
        sys.exit(f"{engine} must be a program with 'datagen' in its name.")
    if not any((ROOT / "syzygy").glob("*.rtbw")):
        sys.exit("syzygy/ has no tablebases, so games would be scored without them.")
    if a.procs < 1 or a.games < 1:
        sys.exit("-p and -g must be at least 1.")

    LOGS.mkdir(parents=True, exist_ok=True)
    first = max((ids_in(DATA, ".viri") | ids_in(LOGS, ".log")) - set(PC_IDS), default=0) + 1
    if first < PC_IDS.stop and first + a.procs > PC_IDS.start:
        first = PC_IDS.stop
    ids = range(first, first + a.procs)
    for i in ids:
        with open(LOGS / f"gen_{i}.log", "w") as log:
            subprocess.Popen(["caffeinate", "-i", "nice", "-n", "10", str(engine),
                              "datagen", str(a.games), str(i)],
                             cwd=ROOT, stdin=subprocess.DEVNULL, stdout=log, stderr=log,
                             start_new_session=True)
    time.sleep(2)
    alive = running()
    ok = [i for i in ids if i in alive]
    print(f"Started {label(ids)} with {engine.name}: {len(ok)} of {a.procs} running, "
          f"about {millions(a.procs * a.games * POS_PER_TRY)} positions when done.")
    for i in ids:
        text = (LOGS / f"gen_{i}.log").read_text().strip()
        if i not in alive or "TB largest: 5" not in text:
            print(f"  gen_{i} looks wrong, its log says: {text or '(nothing)'}")
    print("It keeps going if you close this window. Closing the Mac's lid pauses it.")


def signal_all(which, *signals):
    run = running()
    chosen = [p for i, p in sorted(run.items()) if which == "running" or i in pick(which)]
    if not chosen:
        sys.exit("Nothing is running.")
    for p in chosen:
        for s in signals:
            try:
                os.kill(p["pid"], s)
            except ProcessLookupError:
                pass
    return [p["id"] for p in chosen]


def cmd_pause(a):
    print(f"Paused {label(signal_all(a.which, signal.SIGSTOP))}. Continue with: tools/datagen.py resume")


def cmd_resume(a):
    print(f"Resumed {label(signal_all(a.which, signal.SIGCONT))}.")


def cmd_stop(a):
    # A paused process only sees the stop once it is continued.
    ids = signal_all(a.which, signal.SIGTERM, signal.SIGCONT)
    for _ in range(20):
        left = [i for i in ids if i in running()]
        if not left:
            break
        time.sleep(0.25)
    if left:
        sys.exit(f"{label(left)} did not stop.")
    print(f"Stopped {label(ids)}: about {millions(sum(map(size, ids)) / BYTES_PER_POS)} positions kept.")


def powershell(script):
    script = "$ProgressPreference='SilentlyContinue'; $ErrorActionPreference='Stop'; " + script
    code = base64.b64encode(script.encode("utf-16le")).decode()
    r = subprocess.run(["ssh", *SSH_OPTS, PC, f"powershell -NoProfile -EncodedCommand {code}"],
                       stdin=subprocess.DEVNULL, capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"The PC didn't answer or refused the command. Is it on, with Tailscale connected?\n{r.stderr.strip()}")
    return r.stdout


def pc_hashes(ids, ext):
    out = powershell(f"foreach($i in {','.join(map(str, ids))}){{ $f=\"{PC_DATA}/gen_$i{ext}\"; "
                     "if(Test-Path $f){ \"H $i $((Get-FileHash $f).Hash)\" } }")
    return {int(m[1]): m[2].lower() for m in re.finditer(r"^H (\d+) (\w+)", out, re.M)}


def cmd_send(a):
    ids, run = pick(a.which), running()
    busy = [i for i in ids if i in run]
    if busy:
        sys.exit(f"{label(busy)} is still being written. Run stop first, or pick another batch.")
    ids = [i for i in ids if size(i)]
    if not ids:
        sys.exit("Those files are empty, nothing to send.")

    with tempfile.TemporaryDirectory() as tmp:
        files, hashes = {}, {}
        for i in ids:
            b = data_file(i).read_bytes()
            _, _, bad, end = scan(b)
            if bad:
                sys.exit(f"gen_{i} has {bad} broken game headers, so nothing was sent.")
            files[i] = data_file(i)
            if end != len(b):   # leave the half-written game out of the copy
                b = b[:end]
                files[i] = Path(tmp) / data_file(i).name
                files[i].write_bytes(b)
                print(f"gen_{i}: leaving out a half-written game at the end")
            hashes[i] = hashlib.sha256(b).hexdigest()

        there = pc_hashes(ids, ".viri")
        same = [i for i in ids if there.get(i) == hashes[i]]
        differ = [i for i in ids if i in there and i not in same]
        todo = [i for i in ids if i not in there]
        if same:
            print(f"Already on the PC: {label(same)}")
        if differ:
            print(f"NOT sent, the PC has different files with these numbers: {label(differ)}")
        # Sent as .part and renamed after checking, so the PC never has a partial .viri file.
        for n, i in enumerate(todo, 1):
            print(f"[{n}/{len(todo)}] gen_{i}  {files[i].stat().st_size / 1e6:.1f} MB", flush=True)
            if subprocess.run(["scp", "-q", *SSH_OPTS, str(files[i]),
                               f"{PC}:{PC_DATA}/gen_{i}.viri.part"]).returncode:
                sys.exit("The copy failed. Run the same command again to retry.")
        if todo:
            arrived = pc_hashes(todo, ".viri.part")
            good = [i for i in todo if arrived.get(i) == hashes[i]]
            if good:
                powershell(f"foreach($i in {','.join(map(str, good))}){{ "
                           f"Rename-Item \"{PC_DATA}/gen_$i.viri.part\" \"gen_$i.viri\" }}")
                print(f"Sent and verified {label(good)} -> {PC_DATA}")
            if len(good) != len(todo):
                sys.exit(f"Arrived damaged: {label(set(todo) - set(good))}. Run the same command again.")
        if differ:
            sys.exit(1)
        print("The Mac's copies are still here.")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", metavar="command")
    for name, fn, default in [("status", cmd_status, "latest"), ("list", cmd_list, None),
                              ("check", cmd_check, "latest"), ("start", cmd_start, None),
                              ("pause", cmd_pause, "running"), ("resume", cmd_resume, "running"),
                              ("stop", cmd_stop, "running"), ("send", cmd_send, "latest")]:
        s = sub.add_parser(name)
        s.set_defaults(fn=fn)
        if default:
            s.add_argument("which", nargs="?", default=default,
                           help=f"latest, all, 233 or 233-240 (default: {default})")
        if name == "start":
            s.add_argument("-p", "--procs", type=int, default=8)
            s.add_argument("-g", "--games", type=int, default=250000, help="games tried per process")
            s.add_argument("-e", "--engine", help="default: newest versions/datagen_*")
    a = p.parse_args()
    if not a.cmd:
        a = p.parse_args(["status"])
    a.fn(a)


if __name__ == "__main__":
    main()

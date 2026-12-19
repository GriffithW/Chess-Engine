import chess.pgn, random

RESULT = {"1-0" : 1.0, "0-1" : 0.0, "1/2-1/2" : 0.5}

with open("games.pgn") as f, open("positions.epd", "w") as out:
    while (game := chess.pgn.read_game(f)) is not None:
        result = RESULT.get(game.headers.get("Result"))
        if result is None:
            continue
        board = game.board()
        for ply, move in enumerate(game.mainline_moves()):
            board.push(move)
            if ply < 16 or board.is_check():
                continue
            if random.random() < 0.2:
                out.write(f"{board.fen()} {result}\n")

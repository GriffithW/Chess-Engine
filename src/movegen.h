#pragma once
#include "types.h"
#include "bitboard.h"
#include "board.h"
#include "attacks.h"

namespace movegen {
    void generateMoves(const Board& board, MoveList& moves, GenType type = ALL_MOVES);
    void findCastles(const Board& board, MoveList& moves);
    }
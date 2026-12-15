#pragma once
#include "types.h"
#include "bitboard.h"

namespace attacks {
    void init();

    Bitboard knight(int pos);

    Bitboard king(int pos);

    Bitboard pawn(int pos, int color);

    Bitboard bishop(Bitboard occupied, int pos);

    Bitboard rook(Bitboard occupied, int pos);

    Bitboard queen(Bitboard occupied, int pos);
}
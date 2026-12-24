#pragma once
#include "bitboard.h"
#include "board.h"


namespace TB {
    int probeWDL(const Board& b);
    int probeResultWhite(const Board& b);
};
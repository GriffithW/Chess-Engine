#pragma once
#include "bitboard.h"
#include "board.h"
#include <iostream>
#include <sstream>
#include <string>
#include "movegen.h"
#include "search.h"
#include "transpositiontable.h"

namespace uci {
    void uciLoop();
}
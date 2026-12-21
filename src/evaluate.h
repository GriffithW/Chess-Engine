#pragma once

#include "board.h"
#include "features.h"

namespace evaluate{

    struct Trace {
        int coef[feat::COUNT] = {};
        int phase = 0;
        int fixedMg = 0, fixedEg = 0;
    };

    template <bool TRACE>
    int evaluateImpl(const Board& board, Trace* t);

    inline int evaluate(const Board& board){return evaluateImpl<false>(board, nullptr);};
    bool insufficientMaterial(const Board& board);
    void initPassedMasks();
}
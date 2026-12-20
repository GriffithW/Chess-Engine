#pragma once
#include "bitboard.h"
#include "movegen.h"
#include "board.h"
#include <chrono>
#include "evaluate.h"
#include "transpositiontable.h"
#include <cmath>

namespace search {

    constexpr int NO_EVAL = -1'000'000;
    constexpr int MAX_PLY = 128;
    struct SearchInfo{
        uint64_t nodes = 0;
        bool stopped = false;
        bool canStop = false;
        Move bestMove{};
        std::chrono::steady_clock::time_point start;
        int timeLimitMs = 0;
        Move killers[MAX_PLY][2]{};
        int history[2][64][64]{};
        int evalStack[MAX_PLY + 4];
        int stackPiece[MAX_PLY + 4];
        int stackTo[MAX_PLY + 4];
    };
    void initLMR();
    void checkTime(SearchInfo& info);
    void clearHistory();
    int negamax(Board& board, int depth, int alpha, int beta, int ply, SearchInfo& info, TranspositionTable& table, bool allowNull = true);

    int quiescence(Board& board, int alpha, int beta, int ply, SearchInfo& info);

    int qsearchScore(Board& board);
    Move search(Board& board, int softMs, int hardMs, int depth, TranspositionTable& table, uint64_t* nodesOut = nullptr);
}
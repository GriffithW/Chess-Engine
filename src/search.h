#pragma once
#include "bitboard.h"
#include "movegen.h"
#include "board.h"
#include <chrono>
#include "evaluate.h"
#include "transpositiontable.h"
#include <cmath>
#include <climits>

namespace search {

    constexpr int NO_EVAL = -1'000'000;
    
    struct StackEntry {
        int piece = -1;
        int to = 0;
        int staticEval = NO_EVAL;
        int doubleExt = 0;
        Move killers[2] {};
    };
    struct SearchInfo{
        uint64_t nodes = 0;
        bool stopped = false;
        bool canStop = false;
        Move bestMove{};
        std::chrono::steady_clock::time_point start;
        int timeLimitMs = 0;
        int maxNodes = 0;
        Move pvTable[MAX_PLY][MAX_PLY];
        int pvLength[MAX_PLY];
        int rootScore = 0;
        uint64_t rootNodes[64][64];
        StackEntry stack[MAX_PLY + 4];
    };


#define SEARCH_PARAMS(X) \
    X(rfpMargin, "RfpMargin", 90, 20, 200) \
    X(fpBase, "fpBase", 120, 40,  250) \
    X(fpMult, "fpMult", 90,  40,  160) \
    X(seeQuietMargin, "SeeQuietMargin", 45,  15,  120) \
    X(seeCaptureMargin, "SeeCaptureMargin", 18,  5,  60) \
    X(lmrBase, "LmrBase", 76,  25,  150) \
    X(lmrDivisor, "LmrDivisor", 233,  150,  350) \
    X(lmpBase, "LmpBase", 3,  1,  8) \
    X(nullMoveReduction, "NullMoveReduction", 3,  2,  5) \
    X(histMult, "HistMult", 156,  80,  300) \
    X(histOffset, "HistOffset", 51,  0,  150) \
    X(histMax, "HistMax", 1514,  800,  2500) \
    X(aspirationWindow, "AspirationWindow", 25,  10,  150) \
    X(deltaMargin, "DeltaMargin", 357,  50,  800) \
    X(histPruneMargin, "HistPruneMargin", 2048,  1000,  4000) \
    X(razorMargin, "RazorMargin", 250,  100,  450) \
    X(doubleMargin, "DoubleMargin", 20,  5,  50) \
    X(doubleExtLimit, "DoubleExtLimit", 6,  2,  12) \
    X(lmrPv, "LmrPv", 1024,  0,  2048) \
    X(lmrImproving, "LmrImproving", 1024,  0,  2048) \
    X(lmrHistDiv, "LmrHistDiv", 8192,  4096,  16384) \
    X(rfpImproving, "RfpImproving", 90,  0,  160) \
    X(nmpDepthDiv, "NmpDepthDiv", 3,  2,  6) \
    X(nmpEvalDiv, "NmpEvalDiv", 200,  100,  400) \
    X(nmpEvalMax, "NmpEvalMax", 3,  1,  6) \
    X(lmpMult, "LmpMult", 100,  50,  200) \
    X(lmpImpDiv, "LmpImpDiv", 200,  120,  300) \
    X(seBetaMult, "SeBetaMult", 32,  16,  64) \
    X(qsSeeMargin, "QsSeeMargin", 0,  -50,  150) \
    X(histMalusMult, "HistMalusMult", 156,  80,  300) \
    X(histMalusOffset, "HistMalusOffset", 51,  0, 150) \
    X(histMalusMax, "HistMalusMax", 1514,  800,  2500) \
    X(captHistMult, "CaptHistMult", 156,  80,  300) \
    X(captHistOffset, "CaptHistOffset", 51,  0,  150) \
    X(captHistMax, "CaptHistMax", 1514,  800,  2500) \
    X(captOrderDiv, "CaptOrderDiv", 8,  2,  32) \
    X(captSeeDiv, "CaptSeeDiv", 64,  16,  256) \
    X(corrWeightMax, "CorrWeightMax", 16,  8,  32) \
    X(aspGrowth, "AspGrowth", 200,  130,  300) 

    struct SearchParams {
        #define X(var, name, def, lo, hi) int var = def;
            SEARCH_PARAMS(X)
        #undef X
        bool useFP = true;
        bool useRazoring = false;
        bool useExtensions = true;
        bool useHistoryPruning = true;
    };

    int getCaptHist(int piece, int color, int to, int victim);
    std::string pvString(const SearchInfo& info);
    inline SearchParams params;
    void initLMR();
    void checkTime(SearchInfo& info);
    void clearHistory();
    template <bool DATAGEN>
    int negamaxImpl(Board& board, int depth, int alpha, int beta, int ply, SearchInfo& info, TranspositionTable& table, bool allowNull = true, Move excluded = Move{});

    inline int negamax(Board& board, int depth, int alpha, int beta, int ply, SearchInfo& info, TranspositionTable& table, bool allowNull = true, Move excluded = Move{}){
        return negamaxImpl<false>(board, depth, alpha, beta, ply, info, table, allowNull, excluded);
    }
    int quiescence(Board& board, int alpha, int beta, int ply, SearchInfo& info, TranspositionTable& table);
    int quietScore(const Board& board, Move m, const SearchInfo& info, int p1Piece, int p1To, int p2Piece, int p2To);
    int qsearchScore(Board& board);
    void pickMove(MoveList& moves, int scores[], int start);
    int noisyScore(const Board& board, Move m);

    template<bool DATAGEN>
    Move searchImpl(Board& board, int softMs, int hardMs, int depth, TranspositionTable& table, uint64_t* nodesOut = nullptr, int maxNodes = 0, int* evalOut = nullptr);

    inline Move search(Board& board, int softMs, int hardMs, int depth, TranspositionTable& table, uint64_t* nodesOut = nullptr){
        return searchImpl<false>(board, softMs, hardMs, depth, table, nodesOut , INT_MAX, nullptr);
    }
}
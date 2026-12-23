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
    
    struct SearchInfo{
        uint64_t nodes = 0;
        bool stopped = false;
        bool canStop = false;
        Move bestMove{};
        std::chrono::steady_clock::time_point start;
        int timeLimitMs = 0;
        Move killers[MAX_PLY][2]{};
        int evalStack[MAX_PLY + 4];
        int stackPiece[MAX_PLY + 4];
        int stackTo[MAX_PLY + 4];
        int maxNodes = 0;
        Move pvTable[MAX_PLY][MAX_PLY];
        int pvLength[MAX_PLY];
        int rootScore = 0;
        uint64_t rootNodes[64][64];
        int doubleExt[MAX_PLY + 1];
    };

    struct SearchParams {
        int rfpMargin = 90;
        int fpBase = 120;
        int fpMult = 90;
        int seeQuietMargin = 45;
        int seeCaptureMargin = 18;
        int lmrBase = 76;
        int lmrDivisor = 233;
        int lmrPv = 1024;
        int lmrImproving = 1024;
        int lmrHistDiv = 8192;
        int lmpBase = 3;
        int nullMoveReduction = 3;
        int histMult = 156;
        int histOffset = 51;
        int histMax = 1514;
        int aspirationWindow = 25;
        int deltaMargin = 357;
        int histPruneMargin = 2048;
        int razorMargin = 250;
        int doubleMargin = 20;
        int doubleExtLimit = 6;
        int rfpImproving = 90;
        int nmpDepthDiv = 3;
        int nmpEvalDiv = 200;
        int nmpEvalMax = 3;
        int lmpMult = 100;
        int lmpImpDiv = 200;
        int seBetaMult = 32;
        int qsSeeMargin = 0;
        int histMalusMult = 156;
        int histMalusOffset = 51;
        int histMalusMax = 1514;
        int captHistMult = 156;
        int captHistOffset = 51;
        int captHistMax = 1514;
        int captOrderDiv = 8;
        int captSeeDiv = 64;
        int corrWeightMax = 16;
        int aspGrowth = 200;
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
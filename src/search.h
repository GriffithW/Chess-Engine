#pragma once
#include "bitboard.h"
#include "movegen.h"
#include "board.h"
#include <chrono>
#include "evaluate.h"
#include "transpositiontable.h"
#include <cmath>
#include <climits>
#include "history.h"



inline int LMR_TABLE[64][256];
namespace search {
        
    #define SEARCH_PARAMS(X) \
        X(rfpMargin, "RfpMargin", 90, 20, 200) \
        X(fpBase, "fpBase", 120, 40,  250) \
        X(fpMult, "fpMult", 87,  40,  160) \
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
        X(deltaMargin, "DeltaMargin", 407,  50,  800) \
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
        X(lmpMult, "LmpMult", 106,  50,  200) \
        X(lmpImpDiv, "LmpImpDiv", 196,  120,  300) \
        X(seBetaMult, "SeBetaMult", 32,  16,  64) \
        X(qsSeeMargin, "QsSeeMargin", -13,  -50,  150) \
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
    inline SearchParams params;
    inline void initLMR(){
        for(int d = 1; d < 64; d++){
            for(int m = 1; m < 256; m++){
                LMR_TABLE[d][m] = static_cast<int>(1024 * (search::params.lmrBase / 100.0 + std::log(d) * std::log(m) / (search::params.lmrDivisor / 100.0)));
            }
        }
    }
   
};

struct SearchLimits { int softMs = 0, hardMs = 0, depth = MAX_PLY; uint64_t maxNodes = 0; };
struct SearchResult { Move best{}; int score = 0; uint64_t nodes = 0; };




struct TTProbe {
    bool hit = false;
    Move move {};
    int score = 0;
    int depth = 0;
    Bound bound = EXACT;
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

class Searcher {
    public:

    explicit Searcher(TranspositionTable* table, const Board& root) : table(table), board(root), hist(board){}

    template<bool DATAGEN>
    SearchResult searchImpl(const Board& root, const SearchLimits& limits);

    inline SearchResult search(const Board& root, const SearchLimits& limits){
        return searchImpl<false>(root, limits);
    }
    void clearHist() { hist.clearHistory();}
    //int qsearchScore(const Board& root);;
    private:
        SearchInfo info{};
        TranspositionTable* table;
        Board board;
        History hist;

        std::string pvString() const;
        void checkTime();
        void pickMoveQ(MoveList& moves, int scores[], int start);
        
        std::string scoreToUci(int score);
        bool moveGivesCheck(Move m);
        bool isQuiet(Move m) const;

        void storeTT(uint64_t key, Move m, int score, int ply, int depth, Bound b);
        void storeKiller(StackEntry* ss, Move m);
        bool ttCutoff(const TTProbe& tt, int depth, int alpha, int beta, int& out);
        bool isCapture(Move m) const;
        TTProbe probeTT(uint64_t key, int ply);
        int quiescence(int alpha, int beta, int ply);

        template <bool DATAGEN>
        int negamaxImpl(int depth, int alpha, int beta, int ply);

        inline int negamax(int depth, int alpha, int beta, int ply){
            return negamaxImpl<false>(depth, alpha, beta, ply);
        }
};
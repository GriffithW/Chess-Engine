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
#include "timemanager.h"

struct alignas(64) NodeCounter { std::atomic<uint64_t> n{0}; };
struct SharedState {
    SearchLimits limits;
    std::atomic<bool> stop{false};
    TranspositionTable table;
    std::vector<NodeCounter> nodes;
    std::atomic<bool> pondering{false};
    bool stopped() const { return stop.load(std::memory_order_relaxed); }
    uint64_t totalNodes() const {
        uint64_t sum = 0;
        for(const auto& c : nodes)
            sum += c.n.load(std::memory_order_relaxed);
        return sum;
        }
};

inline int LMR_TABLE[64][256];
inline int LMR_CAPTURE_TABLE[64][256];

namespace search {
        
    #define SEARCH_PARAMS(X) \
        X(rfpMargin, "RfpMargin", 90, 20, 200) \
        X(fpBase, "fpBase", 120, 40,  250) \
        X(fpMult, "fpMult", 87,  40,  160) \
        X(fpDepth, "fpDepth", 8,  3,  14) \
        X(seeQuietMargin, "SeeQuietMargin", 45,  15,  120) \
        X(seeCaptureMargin, "SeeCaptureMargin", 18,  5,  60) \
        X(lmrBase, "LmrBase", 76,  25,  150) \
        X(lmrDivisor, "LmrDivisor", 233,  150,  350) \
        X(lmpBase, "LmpBase", 3,  1,  8) \
        X(lmpDepth, "LmpDepth", 6,  2,  10) \
        X(nullMoveReduction, "NullMoveReduction", 3,  2,  5) \
        X(histMult, "HistMult", 156,  80,  300) \
        X(histOffset, "HistOffset", 51,  0,  150) \
        X(histMax, "HistMax", 1514,  800,  2500) \
        X(aspirationWindow, "AspirationWindow", 25,  10,  150) \
        X(deltaMargin, "DeltaMargin", 451,  50,  800) \
        X(histPruneMargin, "HistPruneMargin", 2048,  1000,  4000) \
        X(razorMult, "RazorMult", 250,  50,  600) \
        X(razorBase, "RazorBase", 300,  50,  600) \
        X(razorDepth, "RazorDepth", 3, 1, 7) \
        X(doubleMargin, "DoubleMargin", 20,  5,  50) \
        X(doubleExtLimit, "DoubleExtLimit", 6,  2,  12) \
        X(lmrPv, "LmrPv", 1024,  0,  2048) \
        X(lmrImproving, "LmrImproving", 1024,  0,  2048) \
        X(lmrHistDiv, "LmrHistDiv", 8192,  4096,  16384) \
        X(lmrCaptBase, "LmrCaptBase", 20, 0, 150) \
        X(lmrCaptDiv, "LmrCaptDiv", 335, 150, 500) \
        X(lmrTtPv, "LmrTtPv", 1024, 0, 4096) \
        X(lmrCaptHistDiv, "LmrCaptHistDiv", 8192, 2048, 32768) \
        X(lmrCut, "LmrCut", 1024,  0,  4096) \
        X(deeperMargin, "DeeperMargin", 50, 0, 200) \
        X(rfpImproving, "RfpImproving", 90,  0,  160) \
        X(rfpDepth, "RfpDepth", 8,  3,  12) \
        X(nmpDepthDiv, "NmpDepthDiv", 3,  2,  6) \
        X(nmpEvalDiv, "NmpEvalDiv", 200,  100,  400) \
        X(nmpEvalMax, "NmpEvalMax", 3,  1,  6) \
        X(lmpMult, "LmpMult", 106,  50,  200) \
        X(lmpImpDiv, "LmpImpDiv", 196,  120,  300) \
        X(seBetaMult, "SeBetaMult", 32,  16,  64) \
        X(qsSeeMargin, "QsSeeMargin", -13,  -50,  150) \
        X(seeValKnight, "SeeValKnight", 300,  200,  450) \
        X(seeValBishop, "SeeValBishop", 300,  200,  450) \
        X(seeValRook, "SeeValRook", 500,  350,  700) \
        X(seeValQueen, "SeeValQueen", 900,  700,  1200) \
        X(seeDepth, "SeeDepth", 8,  4,  12) \
        X(histGravityDiv, "HistGravityDiv", 16384,  10000,  22000) \
        X(histMalusMult, "HistMalusMult", 164,  80,  300) \
        X(histMalusOffset, "HistMalusOffset", 51,  0, 150) \
        X(histMalusMax, "HistMalusMax", 1547,  800,  2500) \
        X(histDepth, "HistDepth", 4,  1,  8) \
        X(captHistMult, "CaptHistMult", 156,  80,  300) \
        X(captHistOffset, "CaptHistOffset", 51,  0,  150) \
        X(captHistMax, "CaptHistMax", 1514,  800,  2500) \
        X(captOrderDiv, "CaptOrderDiv", 8,  2,  32) \
        X(captSeeDiv, "CaptSeeDiv", 64,  16,  256) \
        X(corrWeightMax, "CorrWeightMax", 16,  8,  32) \
        X(corrPawnWeight, "CorrPawnWeight", 50, 10, 200) \
        X(corrNonPawnWeight, "CorrNonPawnWeight", 25, 0, 200) \
        X(corrContWeight, "CorrContWeight", 0, 0, 200) \
        X(aspGrowth, "AspGrowth", 200,  130,  300) \
        X(iirMinDepth, "IIRMinDepth", 4,  1,  8) \
        X(aspDepth, "AspDepth", 5,  2,  10) \
        X(nmpMinDepth, "NmpMinDepth", 3,  1,  6)


    struct SearchParams {
        #define X(var, name, def, lo, hi) int var = def;
            SEARCH_PARAMS(X)
        #undef X
        bool useFP = true;
        bool useRazoring = true;
        bool useExtensions = true;
        bool useHistoryPruning = true;
        bool useCaptureLMR = false;
        bool useRfpTtPv = true;
        bool useExtTtPv = false;
    };

    inline SearchParams params;
    inline void initLMR(){
        for(int d = 1; d < 64; d++){
            for(int m = 1; m < 256; m++){
                LMR_TABLE[d][m] = static_cast<int>(1024 * (search::params.lmrBase / 100.0 + std::log(d) * std::log(m) / (search::params.lmrDivisor / 100.0)));
                LMR_CAPTURE_TABLE[d][m] = static_cast<int>(1024 * (search::params.lmrCaptBase / 100.0 + std::log(d) * std::log(m) / (search::params.lmrCaptDiv / 100.0)));
            }
        }
    }

    inline void initSEE(){
        SEE_VALUE[KNIGHT] = params.seeValKnight;
        SEE_VALUE[BISHOP] = params.seeValBishop;
        SEE_VALUE[ROOK] = params.seeValRook;
        SEE_VALUE[QUEEN] = params.seeValQueen;
    }
   
};

class Searcher {
    public:

    explicit Searcher(int id, SharedState& shared) : id(id), shared(shared), hist(board), timemanager(shared.limits){ table = &shared.table;}

    void clearHist() { hist.clearHistory();}

    SearchResult start();
    void setPosition(const Board& root);
    SearchResult search(const Board& root, const SearchLimits& limits);
    Searcher(const Searcher&) = delete;
    Searcher& operator=(const Searcher&) = delete;
    void restartClock(){timemanager.restart();}
    //int qsearchScore(const Board& root);;
    private:
        SearchInfo info{};
        int id = 0;
        SharedState& shared;
        TranspositionTable* table;
        Board board;
        History hist;
        TimeManager timemanager;
        int lastScore = 0;
        void countNode();
        std::string pvString() const;
        void printInfo(int depth, int score);
        bool shouldAbort();
        std::string scoreToUci(int score);
        bool moveGivesCheck(Move m);
        bool isQuiet(Move m) const;
        void storeTT(uint64_t key, Move m, int score, int eval, int ply, int depth, Bound b, bool pv);
        void storeKiller(StackEntry* ss, Move m);
        bool ttCutoff(const TTProbe& tt, int depth, int alpha, int beta, int& out);
        int quiescence(int alpha, int beta, int ply);

        int aspirationSearch(int depth);

        int negamax(int depth, int alpha, int beta, int ply, bool cutNode);

        struct SingularResult {int extension = 0; bool cutoff = false; };
        SingularResult singularExtension(const TTProbe& tt, int depth, int beta, int ply, bool pvNode, StackEntry* ss, bool cutNode);
        int lmrReduction(int depth, int newDepth, int legal, bool pvNode, bool improving, int histScore, bool cutNode, bool ttPv);
        int lmrCaptureReduction(int depth, int newDepth, int legal, bool pvNode, bool cutNode, int captHist, bool ttPv);
};


#pragma once
#include "bitboard.h"
#include "board.h"
namespace {
    constexpr int MVV[6] = { 100, 300, 320, 500, 900, 0 };
    constexpr int CORR_SIZE = 16384;
    constexpr int CORR_GRAIN = 256;
    constexpr int CORR_MAX = 64 * CORR_GRAIN;
}
class History {
    public:
        History(const Board& b) : board(b) {clearHistory();}
        int quietScore(Move m, const StackEntry* ss) const;
        void clearHistory();
        void updateCorrection(int depth, int bestScore, int rawEval);
        int scoreToTT(int s, int ply);
        int scoreFromTT(int s, int ply);
        int correctEval(int rawEval);
        int noisyScore(Move m) const;
        void updateQuietStats(Move m, int bonus, StackEntry* ss);
        void updateCaptHist(Move m, int bonus);
        int getCaptHist(int piece, int color, int to, int victim) const;
        void gravity(int& h, int bonus);
        int scoreMoveQ(const Move& m, const Move& ttMove) const;
    private:
        const Board& board;
        int contHist[12][64][12][64]{};
        int captHist[12][64][6]{};
        int history[2][64][64]{};
        int corrHist[2][CORR_SIZE]{};
};
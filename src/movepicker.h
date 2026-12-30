#pragma once
#include "bitboard.h"
#include "board.h"
#include "search.h"

class MovePicker {
    public:
        enum Stage { TT, GEN_NOISY, GOOD_NOISY, KILLER1, KILLER2, GEN_QUIET, QUIET, BAD_NOISY, DONE };
        MovePicker(Board& board, Move ttMove, Move killer1, Move killer2, int ply, 
            const SearchInfo& info, const History& hist, bool qsearch = false)
            : board(board), ttMove(ttMove), killer1(killer1), killer2(killer2), ply(ply), 
            info(info), hist(hist), qs(qsearch){}

        Move next();
        void skipQuiets(){skip = true;}
        bool validKiller(Move m) const;
        Stage getStage(){return stage;}
    private:
        void pickMove(MoveList& moves, int scores[], int start);
        Board& board;
        Move ttMove, killer1, killer2;
        int ply;
        const SearchInfo& info;
        int p1Piece, p1To, p2Piece, p2To;

        Stage stage = TT;
        bool skip = false;
        const History& hist;
        MoveList noisy, quiet;
        int noisyScores[256], quietScores[256];
        int idx = 0;
        bool qs = false;
        Move bad[256];
        int badCount = 0, badIdx = 0;
        
        bool alreadyTried(Move m) const {return m == ttMove || m == killer1 || m == killer2; }
};
#pragma once
#include "bitboard.h"
#include "board.h"
#include "search.h"

class MovePicker {
    public:
        MovePicker(Board& board, Move ttMove, Move killer1, Move killer2, int ply, 
            const search::SearchInfo& info, int p1Piece, int p1To, int p2Piece, int p2To)
            : board(board), ttMove(ttMove), killer1(killer1), killer2(killer2), ply(ply), 
            info(info),  p1Piece(p1Piece), p1To(p1To), p2Piece(p2Piece), p2To(p2To){}

        Move next();
        void skipQuiets(){skip = true;}
        bool validKiller(Move m) const;
    private:
        enum Stage { TT, GEN_NOISY, GOOD_NOISY, KILLER1, KILLER2, GEN_QUIET, QUIET, BAD_NOISY, DONE };

        Board& board;
        Move ttMove, killer1, killer2;
        int ply;
        const search::SearchInfo& info;
        int p1Piece, p1To, p2Piece, p2To;

        Stage stage = TT;
        bool skip = false;

        MoveList noisy, quiet;
        int noisyScores[256], quietScores[256];
        int idx = 0;

        Move bad[256];
        int badCount = 0, badIdx = 0;
        
        bool alreadyTried(Move m) const {return m == ttMove || m == killer1 || m == killer2; }
};
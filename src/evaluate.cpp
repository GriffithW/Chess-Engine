#include "evaluate.h"

namespace evaluate{
    constexpr int PIECE_VALUES[6] = { 100, 320, 330, 500, 900, 0};

    int evaluate(const Board& board){
        int score = 0;
        for(int p = PAWN; p <= QUEEN; ++p){
            score += PIECE_VALUES[p] * (popcount(board.getPieceType(p, WHITE)) - popcount(board.getPieceType(p, BLACK)));
        }

        return board.sideToMove() == WHITE ? score : -score;
    }
}
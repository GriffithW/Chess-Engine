#include "movepicker.h"
    bool MovePicker::validKiller(Move m) const {
        if(m == Move{} || m == ttMove)
            return false;
        if(m.flag & (CAPTURE | PROMOTION | EN_PASSANT))
            return false;
        return board.isPsuedoLegal(m);  
    }
    void MovePicker::pickMove(MoveList& moves, int scores[], int start){
        int best = start;
        for(int i = start; i < moves.count; ++i){
            if(scores[i] > scores[best]) best = i;
        }
        std::swap(moves[start], moves[best]);
        std::swap(scores[start], scores[best]);
    }
Move MovePicker::next(){
        switch(stage){
            case TT:
                stage = GEN_NOISY;
                if(!(ttMove == Move{}) && board.isPsuedoLegal(ttMove)
                    && (!qs || !skip || isNoisy(ttMove)))
                    return ttMove;
                [[fallthrough]];

            case GEN_NOISY:
                movegen::generateMoves(board, noisy, NOISY);
                for(int i = 0; i < noisy.count; i++)
                    noisyScores[i] = hist.noisyScore(noisy[i]);
                idx = 0;
                stage = GOOD_NOISY;
                [[fallthrough]];

            case GOOD_NOISY:
                while(idx < noisy.count) {
                    pickMove(noisy, noisyScores, idx);
                    Move m = noisy[idx++];
                    if (m == ttMove) continue;
                    if (!qs && !(m.flag & PROMOTION) && 
                    !board.seeGE(m, -hist.getCaptHist(board.pieceAt(m.from), board.sideToMove(), 
                    m.to, m.flag & EN_PASSANT ? PAWN : board.pieceAt(m.to)) / search::params.captSeeDiv)) 
                        { noisy[badCount++] = m; continue;}
                    return m;
                }
                stage = KILLER1;
                [[fallthrough]];

            case KILLER1:
                stage = KILLER2;
                if(!skip && validKiller(killer1)) return killer1;
                [[fallthrough]];
            
            case KILLER2:
                stage = GEN_QUIET;
                if(!skip && !(killer1 == killer2) && validKiller(killer2)) return killer2;
                [[fallthrough]];

            case GEN_QUIET:
                if(!skip) {
                    movegen::generateMoves(board, quiet, QUIETGEN);
                    for(int i = 0; i < quiet.count; i++)
                        quietScores[i] = hist.quietScore(quiet[i], &info.stack[ply + 2]);
                }
                idx = 0;
                stage = QUIET;
                [[fallthrough]];

            case QUIET:
                while(!skip && idx < quiet.count){
                    pickMove(quiet, quietScores, idx);
                    Move m = quiet[idx++];
                    if(alreadyTried(m)) continue;
                    return m;
                }
                stage = BAD_NOISY;
                [[fallthrough]];
            case BAD_NOISY:
                if(qs && skip) { stage = DONE; return Move{}; }
                if (badIdx < badCount) return noisy[badIdx++];
                stage = DONE;
                [[fallthrough]];

            case DONE:
                return Move{};
        }
        return Move{};
}
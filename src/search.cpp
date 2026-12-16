
#include "search.h"

constexpr int INF  = 1'000'000;
constexpr int MATE = 100'000;


namespace search {
    int scoreMove(Board& board, const Move& m){
        if((m.flag & PROMOTION) && m.promotion == QUEEN) return 200;
        if(!(m.flag & CAPTURE)) return 0;
        int victim = (m.flag & EN_PASSANT) ? PAWN : board.pieceAt(m.to);
        return 100 + victim * 10 - board.pieceAt(m.from);
    }

    void pickMove(MoveList& moves, int scores[], int start){
        int best = start;
        for(int i = start; i < moves.count; ++i){
            if(scores[i] > scores[best]) best = i;
        }
        std::swap(moves[start], moves[best]);
        std::swap(scores[start], scores[best]);
    }
    void checkTime(SearchInfo& info){
        if (!info.canStop || info.timeLimitMs <= 0) return;
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - info.start).count();
        if (elapsed >= info.timeLimitMs) info.stopped = true;
    }
    
    int quiescence(Board& board, int alpha, int beta, int ply, SearchInfo& info){
        if ((info.nodes & 2047) == 0) checkTime(info);   // check the clock every 2048 nodes
        if (info.stopped) return 0;

        info.nodes++;
        bool inCheck = board.isCheck(board.sideToMove());
        if(!inCheck){
            int standpat = evaluate::evaluate(board);
            if(standpat >= beta)
                return beta;
            if(standpat > alpha)
                alpha = standpat;
        }

        MoveList moves;
        movegen::generateMoves(board, moves, inCheck ? ALL_MOVES : CAPTURES_ONLY);


        int legal = 0;
        int scores[256];
        for(int i = 0; i < moves.count; ++i){
            scores[i] = scoreMove(board, moves[i]);
        }

        for(int i = 0; i < moves.count; ++i){
            pickMove(moves, scores, i);
            Move m = moves[i];
            int mover = board.sideToMove();
            board.makeMove(m);
            if(board.isCheck(mover)){
                board.unmakeMove(m);
                continue;
            }

            legal++;
            int score = -quiescence(board, -beta, -alpha, ply + 1, info);
            board.unmakeMove(m);
            if(info.stopped)
                return 0;
            if(score >= beta)
                return beta;
            if(score > alpha)
                alpha = score;

        }
        if(inCheck && legal == 0)  
            return -MATE + ply;

        return alpha;
    }
    int negamax(Board& board, int depth, int alpha, int beta, int ply, SearchInfo& info){
        if ((info.nodes & 2047) == 0) checkTime(info);   // check the clock every 2048 nodes
        if (info.stopped) return 0;

        if(depth == 0) return quiescence(board, alpha, beta, ply, info);
        info.nodes++;

        MoveList moves;
        movegen::generateMoves(board, moves);

        int legal = 0;
        int scores[256];
        for(int i = 0; i < moves.count; ++i){
            if(ply == 0 && moves[i].from == info.bestMove.from && moves[i].to == info.bestMove.to
                    && moves[i].promotion == info.bestMove.promotion)
                    scores[i] = 10'000;
            else
                scores[i] = scoreMove(board, moves[i]);
        }

        for(int i = 0; i < moves.count; ++i){
            int mover = board.sideToMove();
            pickMove(moves, scores, i);
            Move m = moves[i];
            board.makeMove(m);

            if(board.isCheck(mover)){
                board.unmakeMove(m);
                continue;
            }
            legal++;

            int score = -negamax(board, depth - 1, -beta, -alpha, ply + 1, info);
            board.unmakeMove(m);
            if (info.stopped) return 0;

            if(score >= beta){
                return beta;
            }

            if(score > alpha){
                alpha = score;
                if(ply == 0)
                    info.bestMove = m;
            }

        }

        if(legal == 0)
            return board.isCheck(board.sideToMove()) ? -MATE + ply : 0;
        return alpha;
    }

    Move search(Board& board, int timeLimitMs, int maxDepth = 64){
        SearchInfo info;
        info.start = std::chrono::steady_clock::now();
        info.timeLimitMs = timeLimitMs;

        Move best{};
        for(int i = 1; i <= maxDepth; ++i){
            int score = negamax(board, i, -INF, INF, 0, info);
            if(info.stopped) break;

            best = info.bestMove;
            info.canStop = true;

            std::cout << "info depth " << i << " score cp " << score << " nodes " << info.nodes << " pv " 
                            << moveToString(best) << std::endl;
        }
        return best;
    }
}
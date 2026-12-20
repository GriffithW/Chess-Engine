
#include "search.h"

constexpr int INF  = 1'000'000;



namespace search {
    int LMR_TABLE[64][256];
    void initLMR(){
        for(int d = 1; d < 64; d++){
            for(int m = 1; m < 256; m++){
                LMR_TABLE[d][m] = static_cast<int>(0.75 + std::log(d) * std::log(m) / 2.25);
            }
        }
    }
    std::string scoreToUci(int score) {
    if (score > MATE - 1000) {                       
        int plies = MATE - score;                    
        return "mate " + std::to_string((plies + 1) / 2);
    }
    if (score < -MATE + 1000) {                      
        int plies = MATE + score;
        return "mate -" + std::to_string((plies + 1) / 2);
    }
    return "cp " + std::to_string(score);
}
    int scoreToTT(int s, int ply)   { return s >  MATE - 1000 ? s + ply : s < -MATE + 1000 ? s - ply : s; }
    int scoreFromTT(int s, int ply) { return s >  MATE - 1000 ? s - ply : s < -MATE + 1000 ? s + ply : s; }
    
    int scoreMoveQ(Board& board, const Move& m){
        if((m.flag & PROMOTION) && m.promotion == QUEEN) return 200;
        if(!(m.flag & CAPTURE)) return 0;
        int victim = (m.flag & EN_PASSANT) ? PAWN : board.pieceAt(m.to);
        return 100 + victim * 10 - board.pieceAt(m.from);
    }

    void storeKiller(SearchInfo& info, int ply, Move m){
        if(info.killers[ply][0] == m) return;
        info.killers[ply][1] = info.killers[ply][0];
        info.killers[ply][0] = m;
    }

    int scoreCapture(Board& board, const Move& m) {
        int victim = (m.flag & EN_PASSANT) ? PAWN : board.pieceAt(m.to);
        return victim * 10 - board.pieceAt(m.from);
    }

    int scoreMove(Board& board, const Move& m, const Move& ttMove, int ply, const SearchInfo& info) {
    if (m == ttMove)                                  return 1'000'000;   
    if ((m.flag & PROMOTION) && m.promotion == QUEEN) return 200'000;     
    if (m.flag & CAPTURE)                             return 100'000 + scoreCapture(board, m);
    if (ply < MAX_PLY) {
        if (m == info.killers[ply][0])                return 90'000;      
        if (m == info.killers[ply][1])                return 80'000;
    }
    int c = (board.sideToMove() == WHITE) ? 0 : 1;
    return info.history[c][m.from][m.to];                                 
}

    void updateHistory(SearchInfo& info, Move m, int color, int depth){
        int c = color == WHITE ? 0 : 1;
        int& h = info.history[c][m.from][m.to];
        int bonus = depth * depth;
        h += bonus - h * bonus / 16384;
    }
    void applyHistoryMalus(SearchInfo& info, MoveList& moves, int end, int depth, int color){
        int c = color == WHITE ? 0 : 1;
        for(int i = 0; i < end; ++i){
            if(!(moves[i].flag & CAPTURE) && !(moves[i].flag & PROMOTION)){
                int& h = info.history[c][moves[i].from][moves[i].to];
                int bonus = -depth * depth;
                h += bonus - h * -bonus / 16384;
            }
        }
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

    bool isQuiet(Move m){
        return !(m.flag & CAPTURE) && !(m.flag & PROMOTION);
    }
    
    int qsearchScore(Board& board){
        static SearchInfo info;
        info.nodes = 0;
        info.stopped = false;
        info.timeLimitMs = 0;
        return quiescence(board, -INF, INF, 0, info);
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
            scores[i] = scoreMoveQ(board, moves[i]);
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


    int negamax(Board& board, int depth, int alpha, int beta, int ply, SearchInfo& info, TranspositionTable& table, bool allowNull){
        
        if ((info.nodes & 2047) == 0) checkTime(info);   
        if (info.stopped) return 0;
        if(ply > 0 && (board.isRepetition() || board.isFiftyMoves())) return 0;
        if(ply >= MAX_PLY - 1) return evaluate::evaluate(board);

        bool inCheck = board.isCheck(board.sideToMove());
        
        //check extension
        depth = inCheck ? depth + 1 : depth;

        if(depth == 0) return quiescence(board, alpha, beta, ply, info);
        
        //Transpotion table look up
        Move ttMove{};
        Move best{};
        const uint64_t k = board.hashKey();
        const auto& e = table.slot(k);

        if(e.key == k){
            best = e.best;
            ttMove = e.best;
        }
        if(ply > 0 && e.key == k && e.depth >= depth){
            int s = scoreFromTT(e.score, ply);
            if(e.bound == EXACT)
                return std::clamp(s, alpha, beta);
            if(e.bound == LOWER && s >= beta)
                return beta;
            if(e.bound == UPPER && s <= alpha)
                return alpha;
        }
        
        info.nodes++;
        int staticEval = inCheck ? -INF : evaluate::evaluate(board);

        //reverse futility pruning
        int margin = 100;
        bool pvNode = beta - alpha > 1;
        if(!pvNode && ply > 0 && depth <= 6 && !inCheck && staticEval - margin * depth >= beta && std::abs(beta) < MATE - 1000){
            return beta;
        }


        //null move pruning
        int us = board.sideToMove();
        if(allowNull && ply > 0 && depth >= 3 && beta < MATE - 1000 
                && board.hasNonPawnMaterial(us) && !inCheck){
            NullUndo undo = board.makeNullMove();
            int score = -negamax(board, depth - 3, -beta, -beta + 1, ply + 1, info, table, false);
            board.unmakeNullMove(undo);
            if(info.stopped) return 0;
            if(score >= beta) return beta;
        }

        int oldAlpha = alpha;
        MoveList moves;
        movegen::generateMoves(board, moves);

        int legal = 0;
        int scores[256];

        //order moves
        for(int i = 0; i < moves.count; ++i){
            scores[i] = scoreMove(board, moves[i], ttMove, ply, info);
        }
        //for late move pruning
        int quietMoves = 0;

        for(int i = 0; i < moves.count; ++i){
            int mover = board.sideToMove();
            pickMove(moves, scores, i);
            Move m = moves[i];
            bool quiet = !(m.flag & CAPTURE) && !(m.flag & PROMOTION);
            
            board.makeMove(m);

            if(board.isCheck(mover)){
                board.unmakeMove(m);
                continue;
            }
            

            legal++;
            bool givesCheck = board.isCheck(board.sideToMove());

            if(quiet){
                quietMoves++;
                //late move pruning / futility pruning
                if(ply > 0 && !pvNode && !inCheck && !givesCheck && legal > 1 && alpha > -MATE + 1000){
                    bool lmp = depth <= 3 && quietMoves > 3 + depth * depth;
                    bool fp = depth <= 2 && staticEval + 120 * depth <= alpha;
                    if(lmp || fp){
                        board.unmakeMove(m);
                        continue;
                    }
                }
            }
            

            int score;
            int newDepth = depth - 1;

            if(legal == 1){
                score = -negamax(board, newDepth, -beta, -alpha, ply + 1, info, table);
            }else{
                int R = 0;
                if(depth >= 3 && legal > 3 && quiet && !inCheck && !givesCheck){
                    R = LMR_TABLE[std::min(depth, 63)][std::min(legal, 255)];
                    R = std::clamp(R, 0, newDepth - 1);
                }

                score = -negamax(board, newDepth - R, -alpha - 1, -alpha, ply + 1, info, table);

                if( score > alpha && R > 0)
                    score = -negamax(board, newDepth, -alpha - 1, -alpha, ply + 1, info, table);

                if(score > alpha && score < beta)
                    score = -negamax(board, newDepth, -beta, -alpha, ply + 1, info, table);
            }
            
            board.unmakeMove(m);
            if (info.stopped) { return 0;}
            
            if(score >= beta){
                if(quiet){
                    if(ply < MAX_PLY) storeKiller(info, ply, m);
                    updateHistory(info, m, us, depth);
                    applyHistoryMalus(info, moves, i, depth, us);
                }
                table.push({board.hashKey(), m, scoreToTT(beta, ply), depth, LOWER}, board.hashKey());
                return beta;
            }

            if(score > alpha){
                best = m;
                alpha = score;
                if(ply == 0)
                    info.bestMove = m;
            }

        }
        if(legal == 0)
            return inCheck ? -MATE + ply : 0;
        const uint64_t key = board.hashKey();
        Bound bound = alpha > oldAlpha ? EXACT : UPPER;

        table.push({key, best, scoreToTT(alpha, ply), depth, bound}, key);

        return alpha;
    }

    Move search(Board& board, int softMs, int hardMs, int maxDepth, TranspositionTable& table, uint64_t* nodesOut){
        SearchInfo info;
        info.start = std::chrono::steady_clock::now();
        info.timeLimitMs = hardMs;

        Move best{};
        for(int i = 1; i <= maxDepth; ++i){
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - info.start).count();

            if(info.canStop && softMs > 0 && elapsed > softMs / 2) break;
            
            int score = negamax(board, i, -INF, INF, 0, info, table);
            if(info.stopped) {if(i > 1) best = info.bestMove; break;}

            best = info.bestMove;
            info.canStop = true;

            std::cout << "info depth " << i << " score " << scoreToUci(score) << " nodes " << info.nodes << " pv " 
                            << moveToString(best) << std::endl;
        }
        if(nodesOut) *nodesOut = info.nodes;
        return best;
    }
}
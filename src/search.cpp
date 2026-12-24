
#include "search.h"
#include <cstring>
#include <memory>
#include "movepicker.h"
#include "tb.h"
#include "fathom/tbprobe.h"
constexpr int INF  = 1'000'000;



    TTProbe Searcher::probeTT(uint64_t key, int ply){
        const auto& e = table->slot(key);
        if(e.key != key) return {};
        return {true, e.best, scoreFromTT(e.score, ply), e.depth, e.bound};
    }

    bool Searcher::ttCutoff(const TTProbe& tt, int depth, int alpha, int beta, int& out){
        if(!tt.hit || tt.depth < depth) return false;
        if(tt.bound == EXACT) {out = std::clamp(tt.score, alpha, beta); return true;}
        if(tt.bound == LOWER && tt.score >= beta) {out = beta; return true;}
        if(tt.bound == UPPER && tt.score <= alpha) {out = alpha; return true;}
        return false;
    }

    void Searcher::storeTT(uint64_t key, Move m, int score, int ply, int depth, Bound b){
        table->push({key, m, scoreToTT(score, ply), depth, b}, key);
    }


    std::string Searcher::scoreToUci(int score) {
    if (score >  MATE - MAX_PLY) { int plies = MATE - score; return "mate "  + std::to_string((plies + 1) / 2); }
    if (score < -MATE + MAX_PLY) { int plies = MATE + score; return "mate -" + std::to_string((plies + 1) / 2); }
    return "cp " + std::to_string(score);
}

    void Searcher::storeKiller(StackEntry* ss, Move m){
        if(ss->killers[0] == m) return;
        ss->killers[1] = ss->killers[0];
        ss->killers[0] = m;
    }



    std::string Searcher::pvString() const{
        std::string s;
        for(int i = 0; i < info.pvLength[0]; i++){
            if(i) s += ' ';
            s += moveToString(info.pvTable[0][i]);
        }
        return s;
    }

    void Searcher::pickMoveQ(MoveList& moves, int scores[], int start){
        int best = start;
        for(int i = start; i < moves.count; ++i){
            if(scores[i] > scores[best]) best = i;
        }
        std::swap(moves[start], moves[best]);
        std::swap(scores[start], scores[best]);
    }

    void Searcher::checkTime(){
        if (!info.canStop || info.timeLimitMs <= 0) return;
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - info.start).count();
        if (elapsed >= info.timeLimitMs) info.stopped = true;
    }

    bool Searcher::isQuiet(Move m) const{
        return !(m.flag & CAPTURE) && !(m.flag & PROMOTION);
    }

    bool Searcher::moveGivesCheck(Move m){
        int us = board.sideToMove();
        int them = us == WHITE ? BLACK : WHITE;
        int ksq = getLSB(board.getPieceType(KING, them));
        Bitboard kingBB = intToBitPos(ksq);
        Bitboard fromBB = intToBitPos(m.from);

        if(m.flag & CASTLE){
            bool queenside = m.to % 8 == 2;
            int rookFrom = queenside ? m.to - 2 : m.to + 1;
            int rookTo   = queenside ? m.to + 1 : m.to - 1;

            Bitboard occ = board.occupied();
            occ ^= fromBB | intToBitPos(rookFrom);             
            occ |= intToBitPos(m.to) | intToBitPos(rookTo);
            return attacks::rook(occ, rookTo) & kingBB;
        }
        
        Bitboard occ = (board.occupied() ^ fromBB | intToBitPos(m.to));

        if (m.flag & EN_PASSANT)
            occ ^= intToBitPos(m.to + (us == WHITE ? 8 : -8));

        int piece = (m.flag & PROMOTION) ? m.promotion : board.pieceAt(m.from);
        Bitboard direct = 0;
        switch (piece) {
            case PAWN: direct = attacks::pawn(m.to, us);  break;
            case KNIGHT: direct = attacks::knight(m.to);  break;
            case BISHOP: direct = attacks::bishop(occ, m.to); break;
            case ROOK: direct = attacks::rook(occ, m.to); break;
            case QUEEN: direct = attacks::queen(occ, m.to); break;
            default: break;
        }
        if(direct & kingBB) return true;

        Bitboard diag = (board.getPieceType(BISHOP, us) | board.getPieceType(QUEEN, us)) & ~fromBB;
        Bitboard ortho = (board.getPieceType(ROOK, us) | board.getPieceType(QUEEN, us)) & ~fromBB;
        if(attacks::bishop(occ, ksq) & diag) return true;
        if(attacks::rook(occ, ksq) & ortho) return true;

        return false;
    }
    
    // int Searcher::qsearchScore(const Board& board){
    //     static SearchInfo info;
    //     info.nodes = 0;
    //     info.stopped = false;
    //     info.timeLimitMs = 0;
    //     static TranspositionTable tt;
    //     if(tt.empty()) tt.resize(1);
    //     return quiescence(-INF, INF, 0);
    // }

    int Searcher::quiescence(int alpha, int beta, int ply){
        if ((info.nodes & 2047) == 0) checkTime();   // check the clock every 2048 nodes
        if (info.stopped) return 0;

        info.nodes++;
        bool inCheck = board.isCheck(board.sideToMove());


        int oldAlpha = alpha;

        const TTProbe tt = probeTT(board.hashKey(), ply);
        Move ttMove = tt.move;
        Move best = tt.move;

        int cut;
        if(ply > 0 && ttCutoff(tt, 0, alpha, beta, cut))
            return cut;
       

        int standpat;
        if(!inCheck){
            standpat = hist.correctEval(board.nnueEval());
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
            scores[i] = hist.scoreMoveQ(moves[i], ttMove);
        }

        for(int i = 0; i < moves.count; ++i){
            pickMoveQ(moves, scores, i);
            Move m = moves[i];

            if(!inCheck && !board.seeGE(m, -search::params.qsSeeMargin)) continue;
            
            int victim = m.flag & EN_PASSANT ? PAWN : board.pieceAt(m.to);
            if(!inCheck && (m.flag & CAPTURE) &&  !(m.flag & PROMOTION) && standpat + PIECE_VALUES[victim] + search::params.deltaMargin < alpha)
                continue;
            int mover = board.sideToMove();
            board.makeMove(m);
            if(board.isCheck(mover)){
                board.unmakeMove(m);
                continue;
            }

            legal++;
            int score = -quiescence(-beta, -alpha, ply + 1);
            board.unmakeMove(m);
            if(info.stopped)
                return 0;
            if(score >= beta){
                storeTT(board.hashKey(), m, beta, ply, 0, LOWER);
                return beta;
            }
            if(score > alpha){
                alpha = score;
                best = m;
            }

        }
        if(inCheck && legal == 0)  
            return -MATE + ply;

        Bound bound = alpha > oldAlpha ? EXACT : UPPER;
        storeTT(board.hashKey(), best, alpha, ply, 0, bound);

        return alpha;
    }

        template<bool DATAGEN>
    int Searcher::negamaxImpl(int depth, int alpha, int beta, int ply){
        info.pvLength[ply] = ply;
        if ((info.nodes & 2047) == 0) checkTime();   
        if (info.stopped) return 0;
        if(ply > 0 && (board.isRepetition() || board.isFiftyMoves())) return 0;
        if(ply >= MAX_PLY - 1) return board.nnueEval();

        if constexpr (DATAGEN){
            if(info.maxNodes <= info.nodes){
                info.stopped = true;
                return 0;
        }}


        StackEntry* ss = &info.stack[ply + 2];

        bool pvNode = beta - alpha > 1;
        bool excluding = !(ss->excluded == Move{});

        bool inCheck = board.isCheck(board.sideToMove());
        
        //check extension
        depth = inCheck ? depth + 1 : depth;

        if(depth <= 0) return quiescence(alpha, beta, ply);
        
        
        //Transpotion table look up
        const uint64_t k = board.hashKey();
        const TTProbe tt = probeTT(k, ply);
        Move ttMove = tt.move;
        Move best = tt.move;

        info.nodes++;
        int cut;
        if(!pvNode && !excluding && ply > 0 && ttCutoff(tt, depth, alpha, beta, cut))
            return cut;

        if (ply > 0 && !excluding && TB_LARGEST > 0 && board.castlingRights() == 0
            && board.getHalfMoveClock() == 0 && popcount(board.occupied()) <= (int)TB_LARGEST){
            int wdl = TB::probeWDL(board);              
            if (wdl != -1) {
                int score; Bound b;
                if (wdl == 2)      { score =  TB_WIN_SCORE - ply; b = LOWER; }
                else if (wdl == 0) { score = -TB_WIN_SCORE + ply; b = UPPER; }
                else               { score = 0;                   b = EXACT; }

                if (b == EXACT || (b == LOWER && score >= beta) || (b == UPPER && score <= alpha)) {
                    storeTT(k, Move{}, score, ply, std::min(depth + 6, MAX_PLY - 1), b);
                    return b == LOWER ? beta : b == UPPER ? alpha : std::clamp(0, alpha, beta);
                }
            }
        }

        
        int rawEval = inCheck ? NO_EVAL : board.nnueEval();
        int staticEval = inCheck ? NO_EVAL : hist.correctEval(rawEval);
        ss->staticEval = staticEval;


        //razoring
        if(search::params.useRazoring && !inCheck && !excluding && ply > 0 && !pvNode && depth <= 3 && std::abs(alpha) < MATE - 1000 && staticEval + search::params.razorMargin * depth < alpha){
            int qs = quiescence(alpha, beta, ply);
            if(qs <= alpha)
                return qs;
            }
        //improving heuristic for pruning non improving lines
        int improving = false;
        if(!inCheck && (ss - 2)->staticEval != NO_EVAL)
            improving = staticEval > (ss - 2)->staticEval;


        //reverse futility pruning
        
        if(!excluding && !pvNode && ply > 0 && depth <= 8 && !inCheck && std::abs(beta) < MATE - 1000 && staticEval - search::params.rfpMargin * depth + search::params.rfpImproving * improving >= beta){
            return beta;
        }


        //null move pruning
        int us = board.sideToMove();
        if(!pvNode && !excluding && !(ss - 1)->nullMove && ply > 0 && depth >= 3 && beta < MATE - 1000 
                && board.hasNonPawnMaterial(us) && !inCheck && staticEval >= beta){
            (ss + 1)->doubleExt = ss->doubleExt;
            int R = search::params.nullMoveReduction + depth / search::params.nmpDepthDiv + std::min((staticEval - beta) / search::params.nmpEvalDiv, search::params.nmpEvalMax);
            ss->piece = -1;
            ss->nullMove = true;
            NullUndo undo = board.makeNullMove();
            int score = -negamaxImpl<DATAGEN>(depth - R, -beta, -beta + 1, ply + 1);
            board.unmakeNullMove(undo);
            ss->nullMove = false;
            if(info.stopped) return 0;
            if constexpr (DATAGEN){
                if(info.maxNodes <= info.nodes){
                    info.stopped = true;
                    return 0;
            }}
            if(score >= beta) return beta;
        }

        int oldAlpha = alpha;
        int legal = 0;

        int prev1Piece = (ss - 1)->piece;
        int prev1To    = (ss - 1)->to;
        int prev2Piece = (ss - 2)->piece;
        int prev2To    = (ss - 2)->to;

        MovePicker picker(board, ttMove, ss->killers[0], ss->killers[1], ply, info, hist);
        //for late move pruning
        int quietMoves = 0;
        Move quietList[64];
        int quietsTried = 0;
        bool skipQuiets = false;
        
        Move captureList[32];
        int capturesTried = 0;
        if(!tt.hit && depth >= 4) depth--;
        Move m;
        while(!((m = picker.next()) == Move{})){
            int mover = board.sideToMove();

            bool quiet = isQuiet(m);

            if (skipQuiets && quiet) continue;

            if(m == ss->excluded) continue;


            //static exchange evaluation pruning
            int threshhold = quiet ? -search::params.seeQuietMargin * depth : -search::params.seeCaptureMargin * depth * depth;
            if (legal > 0 && ply > 0 && !pvNode && alpha > -MATE + 1000 && depth <= 8 && !inCheck && !board.seeGE(m, threshhold)){
                    continue;
                }

            bool givesCheck = moveGivesCheck(m);

            int histScore = quiet ? hist.quietScore(m, ss) : 0;

            if(quiet){
                quietMoves++;


                //late move pruning / futility pruning /history pruning
                if(ply > 0 && !pvNode && !inCheck && !givesCheck && legal > 1 && alpha > -MATE + 1000){
                    bool lmp = depth <= 3 && quietMoves > (search::params.lmpBase * 100 + search::params.lmpMult * depth * depth) / (improving ? 100  : search::params.lmpImpDiv);
                    bool fp = search::params.useFP && depth <= 8 && staticEval + search::params.fpBase + search::params.fpMult * depth <= alpha;
                    
                    if(lmp || fp ){
                        skipQuiets = true;
                        picker.skipQuiets();
                        continue;
                    }
                    if(search::params.useHistoryPruning && depth <= 4 && histScore < -search::params.histPruneMargin * depth)
                        continue;
                }
            }
            int extension = 0;
            if(m == ttMove && !excluding && ply > 0 && depth >= 8 && tt.hit
               && tt.depth >= depth - 3 && (tt.bound == LOWER || tt.bound == EXACT)){
                int ttScore = tt.score;
                if(std::abs(ttScore) < MATE - 1000){
                    ss->excluded = ttMove;
                    int singularBeta = ttScore - search::params.seBetaMult * depth / 16;
                    int singularDepth = (depth - 1) / 2;
                    int s = negamaxImpl<DATAGEN>(singularDepth, singularBeta - 1, singularBeta, ply);
                    ss->excluded = Move{};
                    if(info.stopped) return 0;
                    if(s < singularBeta){
                        extension = 1;
                        if(search::params.useExtensions && !pvNode && ss->doubleExt < search::params.doubleExtLimit){
                            int db = singularBeta - search::params.doubleMargin;
                            ss->excluded = ttMove;
                            int s2 = negamaxImpl<DATAGEN>(singularDepth, db - 1, db, ply);
                            ss->excluded = Move{};
                            if(info.stopped) return 0;
                            if(s2 < db) extension = 2;
                        }
                    }else if(singularBeta >= beta){
                        return beta;   // multi-cut
                    }
                    else if(search::params.useExtensions && ttScore >= beta)
                        extension = -1;
                }
            }
            (ss + 1)->doubleExt = ss->doubleExt + (extension >= 2); 
            ss->piece = pieceIndex(us, board.pieceAt(m.from));
            ss->to = m.to;
            uint64_t nodeBefore = info.nodes;

            board.makeMove(m);

            if(board.isCheck(mover)){
                board.unmakeMove(m);
                continue;
            }
            

            legal++;
            

            int score;
            int newDepth = depth - 1 + extension;

            if(legal == 1){
                score = -negamaxImpl<DATAGEN>(newDepth, -beta, -alpha, ply + 1);
            }else{
                
                int R = 0;
                if(depth >= 3 && legal > 3 && quiet && !inCheck && !givesCheck){
                    R = LMR_TABLE[std::min(depth, 63)][std::min(legal, 255)];
                    R -= histScore * 1024 / search::params.lmrHistDiv;
                    R -= pvNode * search::params.lmrPv;
                    if(!improving)
                        R += search::params.lmrImproving;
                    R = std::clamp(R / 1024, 0, newDepth - 1);
                }

                score = -negamaxImpl<DATAGEN>(newDepth - R, -alpha - 1, -alpha, ply + 1);

                if( score > alpha && R > 0)
                    score = -negamaxImpl<DATAGEN>(newDepth, -alpha - 1, -alpha, ply + 1);

                if(score > alpha && score < beta)
                    score = -negamaxImpl<DATAGEN>(newDepth, -beta, -alpha, ply + 1);
            }
            
            board.unmakeMove(m);

            if(ply == 0)
                info.rootNodes[m.from][m.to] += info.nodes - nodeBefore;

            if (info.stopped) { return 0;}
            if constexpr (DATAGEN){
                if(info.maxNodes <= info.nodes){
                    info.stopped = true;
                    return 0;
            }}
            if(score >= beta){
                if(ply == 0){
                    info.bestMove = m;
                    info.rootScore = score;
                    info.pvTable[0][0] = m;
                    for(int j = 1; j < info.pvLength[1]; j++)
                        info.pvTable[0][j] = info.pvTable[1][j];
                    info.pvLength[0] = std::max(info.pvLength[1], 1);
                }


                int bonus = std::min(search::params.histMult * depth - search::params.histOffset, search::params.histMax);
                int malus = std::min(search::params.histMalusMult * depth - search::params.histMalusOffset, search::params.histMalusMax);
                int cBonus = std::min(search::params.captHistMult * depth - search::params.captHistOffset, search::params.captHistMax);
                if(quiet){
                    if(ply < MAX_PLY) storeKiller(ss, m);
                    hist.updateQuietStats(m, bonus, ss);
                    for(int j = 0; j < quietsTried; j++)
                        hist.updateQuietStats(quietList[j], -malus, ss);
                }
                else{
                    hist.updateCaptHist(m, cBonus);
                }
                for(int j = 0; j < capturesTried; j++){
                    hist.updateCaptHist(captureList[j], -cBonus);
                }

                if(!excluding && !inCheck && quiet && beta > staticEval && std::abs(beta) < MATE - 1000)
                    hist.updateCorrection(depth, beta, rawEval);

                if(!excluding)
                    storeTT(board.hashKey(), m, beta, ply, depth, LOWER);

                return beta;
            }

            if(quiet && quietsTried < 64)
                quietList[quietsTried++] = m;
            else if(!quiet && capturesTried < 32) captureList[capturesTried++] = m;

            if(score > alpha){
                best = m;
                alpha = score;


                info.pvTable[ply][ply] = m;
                for(int j = ply + 1; j < info.pvLength[ply + 1]; j++){
                    info.pvTable[ply][j] = info.pvTable[ply + 1][j];
                }
                info.pvLength[ply] = info.pvLength[ply + 1];
                if(ply == 0){
                    info.bestMove = m;
                    info.rootScore = score;
                }
            }

        }
        if(legal == 0){
            if (excluding) return alpha;
            return inCheck ? -MATE + ply : 0;
        }
        bool bestQuiet = !(best.flag & CAPTURE) && !(best.flag & PROMOTION);
        if(!excluding && !inCheck && std::abs(alpha) < MATE - 1000){
            if(alpha > oldAlpha ? bestQuiet : (alpha < staticEval)){
                hist.updateCorrection(depth, alpha, rawEval);
            }
        }
        Bound bound = alpha > oldAlpha ? EXACT : UPPER;

        if(!excluding)
            storeTT(board.hashKey(), best, alpha, ply, depth, bound);

        return alpha;
    }



        template<bool DATAGEN>
    SearchResult Searcher::searchImpl(const Board& root, const SearchLimits& limits){
        info.nodes = 0; info.stopped = false; info.canStop = false;
        info.bestMove = Move{}; info.rootScore = 0; info.maxNodes = 0;
        std::memset(info.rootNodes, 0, sizeof(info.rootNodes));
        std::memset(info.pvLength, 0, sizeof(info.pvLength));
        board = root;
        info.start = std::chrono::steady_clock::now();
        int softMs = limits.softMs;
        int hardMs = limits.hardMs; 
        info.timeLimitMs = hardMs;
        int depth = limits.depth;
        if constexpr (DATAGEN){
            info.maxNodes = limits.maxNodes;
        }
        SearchResult res;
        for(auto& e : info.stack) e = StackEntry{};
        int lastScore = 0;
        Move best{};
        int stability = 0;
        Move prevBest{};
        
        double softLimit = softMs / 2.0;
        for(int i = 1; i <= limits.depth; ++i){
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - info.start).count();

            if(info.canStop && softMs > 0 && elapsed > softLimit) break;  
            int delta = search::params.aspirationWindow;
            int alpha = i <= 5 ? -INF : lastScore - delta;
            int beta = i <= 5 ? INF : lastScore + delta;
            int score;
            while(true){
                info.stack[2].doubleExt = 0;
                score = negamaxImpl<DATAGEN>(i, alpha, beta, 0);
                if(info.stopped) break;
                delta = delta * search::params.aspGrowth / 100;
                if(score <= alpha && alpha > -INF) alpha = delta > 1000 ? -INF : score - delta;
                else if(score >= beta ) beta = delta > 1000 ? INF : score + delta;
                else break;
            }
            
            if(info.stopped) {
                if(i > 1){ 
                best = info.bestMove; 
                if constexpr (!DATAGEN){
                    if (info.pvLength[0] > 0){
                        std::cout << "info depth " << i << " score " << scoreToUci(info.rootScore) << " nodes " << info.nodes << " pv " 
                            << pvString() << std::endl;}
                }
                }
                break;
            }

            best = info.bestMove;
            info.canStop = true;
            lastScore = score;
            if constexpr (!DATAGEN){
                std::cout << "info depth " << i << " score " << scoreToUci(score) << " nodes " << info.nodes << " pv " 
                            << pvString() << std::endl;
            }
            if(best == prevBest) stability = std::min(stability + 1, 4);
            else stability = 0;
            prevBest = best;
            if(i >= 6 && softMs > 0){
                double bestFraction = static_cast<double>(info.rootNodes[best.from][best.to]) / std::max<uint64_t>(info.nodes, 1);
                double nodeScale = (1.5 - bestFraction) * 1.35;

                static constexpr double STABILITY[5] = {2.2, 1.6, 1.3, 1.1, 0.9};
                softLimit = std::min<double>(softMs / 2.0 * nodeScale * STABILITY[stability], hardMs);
            }
        }
        res.nodes = info.nodes;
        if constexpr (DATAGEN){
            res.score = lastScore;
        }
        res.best = best;
        return res;
    }

    template SearchResult Searcher::searchImpl<false>(const Board&, const SearchLimits&);
    template SearchResult Searcher::searchImpl<true>(const Board&, const SearchLimits&);
    template int Searcher::negamaxImpl<false>(int, int, int, int);
    template int Searcher::negamaxImpl<true>(int, int, int, int);


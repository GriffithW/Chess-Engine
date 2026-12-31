
#include "search.h"
#include <cstring>
#include <memory>
#include "movepicker.h"
#include "tb.h"
#include "fathom/tbprobe.h"
#include <thread>
#include <chrono>
constexpr int INF  = 1'000'000;
    void Searcher::countNode(){
        shared.nodes[id].n.store(shared.nodes[id].n.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
    }

    bool Searcher::ttCutoff(const TTProbe& tt, int depth, int alpha, int beta, int& out){
        if(!tt.hit || tt.depth < depth) return false;
        if(tt.bound == EXACT 
            || (tt.bound == LOWER && tt.score >= beta) 
            || (tt.bound == UPPER && tt.score <= alpha)) {out = tt.score; return true;}
        return false;
    }

    void Searcher::storeTT(uint64_t key, Move m, int score, int eval, int ply, int depth, Bound b, bool pv){
        table->push({key, m, scoreToTT(score, ply), eval, depth, b, pv}, key);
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

    static bool isValidTTEval(const TTProbe& tt, int eval){
        if(tt.hit && std::abs(tt.score) < TB_WIN_SCORE - MAX_PLY
            && (tt.bound == EXACT 
                || (tt.bound == LOWER && tt.score > eval)
                || (tt.bound == UPPER && tt.score < eval)))
                return true;
        return false;
    }


    std::string Searcher::pvString() const{
        std::string s;
        for(int i = 0; i < info.pvLength[0]; i++){
            if(i) s += ' ';
            s += moveToString(info.pvTable[0][i]);
        }
        return s;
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
        
        Bitboard occ = ((board.occupied() ^ fromBB) | intToBitPos(m.to));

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
    
    void Searcher::printInfo(int depth, int score){
        uint64_t  n = shared.totalNodes();
        int64_t ms = timemanager.elapsedMs();
        uint64_t nps = n * 1000 / std::max<int64_t>(ms, 1);
        std::cout << "info depth " << depth
                  << " score " << scoreToUci(score)
                  << " time " << ms
                  << " nodes " << n
                  << " nps " << nps
                  << " hashfull " << table->hashfull()
                  << " pv " << pvString() << std::endl;
    }

    bool Searcher::shouldAbort(){
        uint64_t n = shared.nodes[id].n.load(std::memory_order_relaxed);
        if(shared.limits.hardNodes && n >= shared.limits.hardNodes) shared.stop = true;
        if(!shared.pondering && id == 0 && (n & 2047) == 0 && info.canStop && timemanager.hardLimitReached())
            shared.stop = true;
        return shared.stopped();
    }

    void Searcher::setPosition(const Board& root){
        info.bestMove = Move{}; info.rootScore = 0;
        lastScore = 0;
        std::memset(info.rootNodes, 0, sizeof(info.rootNodes));
        std::memset(info.pvLength, 0, sizeof(info.pvLength));
        board.copyFrom(root);
        for(auto& e : info.stack) e = StackEntry{};
        info.canStop = false;
        info.completedDepth = 0;
        shared.nodes[id].n.store(0, std::memory_order_relaxed);
    }
    int Searcher::lmrReduction(int depth, int newDepth, int legal, bool pvNode, bool improving, int histScore, bool cutNode, bool ttPv){
        int R = LMR_TABLE[std::min(depth, 63)][std::min(legal, 255)];
        R -= histScore * 1024 / search::params.lmrHistDiv;
        R += cutNode * search::params.lmrCut;
        R -= pvNode * search::params.lmrPv;
        R -= ttPv * search::params.lmrTtPv;
        if(!improving)
            R += search::params.lmrImproving;
        R = std::clamp(R / 1024, 0, newDepth - 1);
        return R;
    }

    int Searcher::lmrCaptureReduction(int depth, int newDepth, int legal, bool pvNode, bool cutNode, int captHist, bool ttPv){
        const auto& P = search::params;
        int R = LMR_CAPTURE_TABLE[std::min(depth, 63)][std::min(legal, 255)];
        R -= captHist * 1024 / P.lmrCaptHistDiv;
        R += cutNode * P.lmrCut;
        R -= pvNode * P.lmrPv;
        R -= ttPv * P.lmrTtPv;
        return std::clamp(R / 1024, 0, newDepth - 1);
    }
    Searcher::SingularResult Searcher::singularExtension(const TTProbe& tt, int depth, int beta, int ply, bool pvNode, StackEntry* ss, bool cutNode){
        
        SingularResult r;
        int ttScore = tt.score;
        if(std::abs(ttScore) >= MATE - 1000) return r;

        int singularBeta = ttScore - search::params.seBetaMult * depth / 16;
        int singularDepth = (depth - 1) / 2;
        
        ss->excluded = tt.move;
        int s = negamax(singularDepth, singularBeta - 1, singularBeta, ply, cutNode);
        ss->excluded = Move{};

        if(shared.stopped()) return r;

        if(s < singularBeta){
            r.extension = 1;
            if(search::params.useExtensions && (!ss->ttPv || !search::params.useExtTtPv) && !pvNode && ss->doubleExt < search::params.doubleExtLimit){
                int db = singularBeta - search::params.doubleMargin;
                ss->excluded = tt.move;
                int s2 = negamax(singularDepth, db - 1, db, ply, cutNode);
                ss->excluded = Move{};
                if(shared.stopped()) return r;
                if(s2 < db) r.extension = 2;
            }
        }
        else if(singularBeta >= beta) r.cutoff = true;   
        else if(search::params.useExtensions && ttScore >= beta) r.extension = -1;
        else if(cutNode) r.extension = -2;
        return r;
    }


    int Searcher::quiescence(int alpha, int beta, int ply){
        if (shouldAbort()) return 0;

        countNode();
        bool inCheck = board.inCheck();
        bool pvNode = beta - alpha > 1;
        int oldAlpha = alpha;
        const auto& P = search::params;
        const TTProbe tt = table->probeTT(board.hashKey(), ply);
        Move ttMove = tt.move;
        Move best = tt.move;
        const bool ttPv = pvNode || (tt.hit && tt.pvNode);

        int cut;
        if(ply > 0 && ttCutoff(tt, 0, alpha, beta, cut))
            return cut;
        
        StackEntry* ss = &info.stack[ply + 2];
        int raw = NO_EVAL;
        int standpat;
        int bestScore = -INF;
        if(!inCheck){
            raw = (tt.eval != NO_EVAL) ? tt.eval : board.nnueEval();
            standpat = hist.correctEval(raw, (ss - 1)->piece, (ss - 1)->to);
            if(isValidTTEval(tt, standpat))
                standpat = tt.score;

            if(tt.eval == NO_EVAL){
                storeTT(board.hashKey(), Move{}, NO_SCORE, raw, ply, NO_DEPTH, NONE, ttPv);
            }

            bestScore = standpat;

            if(standpat >= beta)
                return standpat;
            if(standpat > alpha)
                alpha = standpat;
            
        }
        MovePicker picker(board, ttMove, Move{}, Move{},  ply, info, hist, true);
        if(!inCheck) picker.skipQuiets();

        int legal = 0;
        Move m;
        while(!((m = picker.next()) == Move{})){

            int victim = m.flag & EN_PASSANT ? PAWN : board.pieceAt(m.to);
            if(!inCheck && (m.flag & CAPTURE) &&  !(m.flag & PROMOTION)){
                int futilityValue = standpat + PIECE_VALUES[victim] + P.deltaMargin;
                if(futilityValue < alpha){
                    bestScore = std::max(bestScore, futilityValue);
                    continue;
                }
            }
            
            if(!inCheck && (m.flag & PROMOTION) && m.promotion != QUEEN) continue;
            if(!inCheck && !board.seeGE(m, -P.qsSeeMargin)) continue;
            if(!board.isLegal(m))
                continue;    

            ss->piece = pieceIndex(board.sideToMove(), board.pieceAt(m.from));
            ss->to = m.to;

            board.makeMove(m);
            table->prefetch(board.hashKey());
            

            legal++;
            int score = -quiescence(-beta, -alpha, ply + 1);
            board.unmakeMove(m);

            if(shared.stopped())
                return 0;

            if(score > bestScore) bestScore = score;
            if(score >= beta){
                storeTT(board.hashKey(), m, score, raw, ply, 0, LOWER, ttPv);
                return score;
            }
            if(score > alpha) {alpha = score; best = m; }
        }
        if(inCheck && legal == 0)  
            return -MATE + ply;

        Bound bound = bestScore > oldAlpha ? EXACT : UPPER;
        storeTT(board.hashKey(), best, bestScore, raw, ply, 0, bound, ttPv);

        return bestScore;
    }

    int Searcher::negamax(int depth, int alpha, int beta, int ply, bool cutNode){
        info.pvLength[ply] = ply;

        if (shouldAbort()) return 0;

        if(ply > 0 && (board.isRepetition() || board.isFiftyMoves())) return 0;
        if(ply >= MAX_PLY - 1) return board.nnueEval();

        const auto& P = search::params;

        StackEntry* ss = &info.stack[ply + 2];

        bool pvNode = beta - alpha > 1;
        bool excluding = !(ss->excluded == Move{});

        bool inCheck = board.inCheck();
        
        //check extension
        depth = inCheck ? depth + 1 : depth;

        if(depth <= 0) return quiescence(alpha, beta, ply);
        
        
        //Transpotion table look up
        const uint64_t k = board.hashKey();
        const TTProbe tt = table->probeTT(k, ply);
        const bool ttPv = excluding ? ss->ttPv : (pvNode || (tt.hit && tt.pvNode));
        ss->ttPv = ttPv;
        Move ttMove = tt.move;
        Move best = tt.move;

        countNode();
        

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
                    storeTT(k, Move{}, score, NO_EVAL, ply, std::min(depth + 6, MAX_PLY - 1), b, ttPv);
                    return score;
                }
            }
        }

        
        int rawEval = NO_EVAL;
        if(!inCheck)
            rawEval = (tt.eval != NO_EVAL) ? tt.eval : board.nnueEval();

        int staticEval = inCheck ? NO_EVAL : hist.correctEval(rawEval, (ss - 1)->piece, (ss - 1)->to);
        ss->staticEval = staticEval;

        int eval = staticEval;
        if(!inCheck && !excluding && isValidTTEval(tt, eval))
            eval = tt.score;

        if(tt.eval == NO_EVAL && !inCheck && !excluding){
                storeTT(board.hashKey(), Move{}, NO_SCORE, rawEval, ply, NO_DEPTH, NONE, ttPv);
            }

        
       

        //razoring
        if(P.useRazoring && !inCheck && !excluding && ply > 0 && !pvNode && depth <= 3 && std::abs(alpha) < MATE - 1000 && eval + P.razorMargin * depth < alpha){
            int qs = quiescence(alpha, beta, ply);
            if(qs <= alpha)
                return qs;
            }
        //improving heuristic for pruning non improving lines
        int improving = false;
        if(!inCheck && (ss - 2)->staticEval != NO_EVAL)
            improving = staticEval > (ss - 2)->staticEval;


        //reverse futility pruning
        int rfpDepth = depth + (ss->ttPv && P.useRfpTtPv);
        if(!excluding && !pvNode && ply > 0 && depth <= 8 && !inCheck && std::abs(beta) < MATE - 1000 
            && eval - P.rfpMargin * rfpDepth + P.rfpImproving * improving >= beta){
            return beta;
        }


        //null move pruning
        int us = board.sideToMove();
        if(!pvNode && !excluding && !(ss - 1)->nullMove && ply > 0 && depth >= 3 && beta < MATE - 1000 
                && board.hasNonPawnMaterial(us) && !inCheck && eval >= beta){
            (ss + 1)->doubleExt = ss->doubleExt;
            int R = P.nullMoveReduction + depth / P.nmpDepthDiv + std::min((eval - beta) / P.nmpEvalDiv, P.nmpEvalMax);
            ss->piece = -1;
            ss->nullMove = true;
            
            NullUndo undo = board.makeNullMove();
            table->prefetch(board.hashKey());
            int score = -negamax(depth - R, -beta, -beta + 1, ply + 1, !cutNode);
            board.unmakeNullMove(undo);
            ss->nullMove = false;

            if(shared.stopped()) return 0;

            if(score >= beta) return std::abs(score) >= TB_WIN_SCORE - MAX_PLY ? beta : score;
        }

        int bestScore = -INF;
        int oldAlpha = alpha;
        int legal = 0;
        MovePicker picker(board, ttMove, ss->killers[0], ss->killers[1], ply, info, hist);
        //for late move pruning
        int quietMoves = 0;
        Move quietList[64];
        int quietsTried = 0;
        bool skipQuiets = false;
        
        Move captureList[32];
        int capturesTried = 0;
        if(depth >= 4 && (pvNode || cutNode) && (ttMove == Move{} || tt.depth < depth - 4)) depth--;
        Move m;

        while(!((m = picker.next()) == Move{})){

            bool quiet = isQuiet(m);

            if (skipQuiets && quiet) continue;

            if(m == ss->excluded) continue;


            //static exchange evaluation pruning
            int threshhold = quiet ? -P.seeQuietMargin * depth : -P.seeCaptureMargin * depth * depth;
            if (legal > 0 && ply > 0 && !pvNode && alpha > -MATE + 1000 && depth <= 8 && !inCheck && !board.seeGE(m, threshhold)){
                    continue;
                }
            
            bool badNoisy = P.useCaptureLMR && !quiet && picker.getStage() == MovePicker::BAD_NOISY;
            int captHistScore = 0;

            if(badNoisy){
                int victim = m.flag & EN_PASSANT ? PAWN : board.pieceAt(m.to);
                captHistScore = hist.getCaptHist(board.pieceAt(m.from), board.sideToMove(), m.to, victim);
            }

            bool givesCheck = (quiet || badNoisy) && moveGivesCheck(m);

            int histScore = quiet ? hist.quietScore(m, ss) : 0;

            if(quiet){
                quietMoves++;

                //late move pruning / futility pruning /history pruning
                if(ply > 0 && !pvNode && !inCheck && !givesCheck && legal > 1 && alpha > -MATE + 1000){
                    bool lmp = depth <= 6 && quietMoves > (P.lmpBase * 100 + P.lmpMult * depth * depth) / (improving ? 100  : P.lmpImpDiv);
                    bool fp = P.useFP && depth <= 8 && eval + P.fpBase + P.fpMult * depth <= alpha;
                    
                    if(fp) bestScore = std::max(bestScore, eval + P.fpBase + P.fpMult * depth);
                    if(lmp || fp ){
                        skipQuiets = true;
                        picker.skipQuiets();
                        continue;
                    }

                    if(P.useHistoryPruning && depth <= 4 && histScore < -P.histPruneMargin * depth)
                        continue;
                }
            }

            int extension = 0;
            if(m == ttMove && !excluding && ply > 0 && depth >= 8 && tt.hit
               && tt.depth >= depth - 3 && (tt.bound == LOWER || tt.bound == EXACT)){
                SingularResult se = singularExtension(tt, depth, beta, ply, pvNode, ss, cutNode);
                if(shared.stopped()) return 0;
                if(se.cutoff) return beta;
                extension = se.extension;
            }

            (ss + 1)->doubleExt = ss->doubleExt + (extension >= 2); 
            ss->piece = pieceIndex(us, board.pieceAt(m.from));
            ss->to = m.to;
            uint64_t nodeBefore = shared.nodes[id].n.load(std::memory_order_relaxed);

            if(!board.isLegal(m))
                continue;
            board.makeMove(m);
            table->prefetch(board.hashKey());
            
            legal++;

            int score;
            int newDepth = depth - 1 + extension;

            if(legal == 1){
                score = -negamax(newDepth, -beta, -alpha, ply + 1, pvNode ? false : !cutNode);
            }else{
                
                int R = 0;
                if(depth >= 3 && legal > 3 && !inCheck && !givesCheck){
                    if(quiet)
                        R = lmrReduction(depth, newDepth, legal, pvNode, improving, histScore, cutNode, ttPv);
                    else if(badNoisy){
                        R = lmrCaptureReduction(depth, newDepth, legal, pvNode, cutNode, captHistScore, ttPv);
                    }
                }

                score = -negamax(newDepth - R, -alpha - 1, -alpha, ply + 1, true);

                if( score > alpha && R > 0){
                    // bool deeper = score > bestScore + P.deeperMargin + 2 * newDepth;
                    // bool shallower = score < bestScore + 8;
                    // newDepth += deeper - shallower;
                    score = -negamax(newDepth, -alpha - 1, -alpha, ply + 1, !cutNode);
                }
                if(score > alpha && score < beta)
                    score = -negamax(newDepth, -beta, -alpha, ply + 1, false);
            }
            
            board.unmakeMove(m);

            if(ply == 0)
                info.rootNodes[m.from][m.to] += shared.nodes[id].n.load(std::memory_order_relaxed) - nodeBefore;

            if (shared.stopped())
                return 0;
            
            if(score > bestScore) bestScore = score;
            if(score >= beta){
                if(ply == 0){
                    info.bestMove = m;
                    info.rootScore = score;
                    info.pvTable[0][0] = m;
                    for(int j = 1; j < info.pvLength[1]; j++)
                        info.pvTable[0][j] = info.pvTable[1][j];
                    info.pvLength[0] = std::max(info.pvLength[1], 1);
                }


                int bonus = std::min(P.histMult * depth - P.histOffset, P.histMax);
                int malus = std::min(P.histMalusMult * depth - P.histMalusOffset, P.histMalusMax);
                int cBonus = std::min(P.captHistMult * depth - P.captHistOffset, P.captHistMax);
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
                
                int corrScore = std::min(score, beta);
                if(!excluding && !inCheck && quiet && corrScore > staticEval && std::abs(score) < MATE - 1000)
                    hist.updateCorrection(depth, corrScore, rawEval, (ss - 1)->piece, (ss - 1)->to);

                if(!excluding)
                    storeTT(board.hashKey(), m, score, (inCheck ? NO_EVAL : rawEval), ply, depth, LOWER, ttPv);

                return score;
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
        int corrScore = std::clamp(bestScore, oldAlpha, beta);

        if(!excluding && !inCheck && std::abs(corrScore) < MATE - 1000){
            if(corrScore > oldAlpha ? bestQuiet : (corrScore < staticEval)){
                hist.updateCorrection(depth, corrScore, rawEval, (ss - 1)->piece, (ss - 1)->to);
            }
        }
        Bound bound = bestScore > oldAlpha ? EXACT : UPPER;

        if(!excluding)
            storeTT(board.hashKey(), best, bestScore, (inCheck ? NO_EVAL : rawEval), ply, depth, bound, ttPv);

        return bestScore;
    }


    int Searcher::aspirationSearch(int depth){
         int delta = search::params.aspirationWindow;
            int alpha = depth <= 5 ? -INF : lastScore - delta;
            int beta = depth <= 5 ? INF : lastScore + delta;
            int score;
            while(true){
                info.stack[2].doubleExt = 0;
                score = negamax(depth, alpha, beta, 0, false);
                if(shared.stopped()) break;
                delta = delta * search::params.aspGrowth / 100;
                if(score <= alpha && alpha > -INF) alpha = delta > 1000 ? -INF : score - delta;
                else if(score >= beta ) beta = delta > 1000 ? INF : score + delta;
                else break;
            }
            return score;
    }

    SearchResult Searcher::start(){
        SearchResult res;
        Move best{};
        int stability = 0;
        Move prevBest{};
        Move ponderMove{};
        MoveList moves; //for pondering safety
        movegen::generateMoves(board, moves);
        for(const Move& m : moves){
            int us = board.sideToMove();
            board.makeMove(m);
            bool legal = !board.isCheck(us);
            board.unmakeMove(m);
            if(legal){ best = m; break; }
        }
        timemanager.setLimits(shared.limits);
        for(int i = 1; i <= shared.limits.depth; ++i){
            if(!shared.pondering && id == 0 && info.canStop && timemanager.shouldStop()) break;
            if(shared.limits.softNodes && shared.nodes[id].n >= shared.limits.softNodes) break;

            int score = aspirationSearch(i);
            if(shared.stopped()) {
                if(id == 0 && i > 1){ 
                    best = info.bestMove; 
                    if (!shared.limits.silent){
                        if(info.pvLength[0] == 0 && !(best == prevBest)){
                            info.pvTable[0][0] = best;
                            info.pvLength[0] = 1;
                        }
                        if (info.pvLength[0] > 0)
                            printInfo(i, info.rootScore);
                    }
                }
                break;
            }
            lastScore = score;
            best = info.bestMove;
            info.canStop = true;
            info.completedDepth = i;
            ponderMove = info.pvLength[0] > 1 ? info.pvTable[0][1] : Move{};
                if (!shared.limits.silent){
                    if(id == 0){  
                        printInfo(i, lastScore);
                    }
                }

            if(best == prevBest) stability = std::min(stability + 1, 4);
            else stability = 0;

            prevBest = best;

            if(id == 0 && i >= 6 && shared.limits.softMs > 0){
                double bestFraction = static_cast<double>(info.rootNodes[best.from][best.to]) / std::max<uint64_t>(shared.nodes[id].n.load(std::memory_order_relaxed), 1);
                double nodeScale = (1.5 - bestFraction) * 1.35;

                static constexpr double STABILITY[5] = {2.2, 1.6, 1.3, 1.1, 0.9};
                timemanager.updateSoftLimit(std::min<double>(shared.limits.softMs / 2.0 * nodeScale * STABILITY[stability], shared.limits.hardMs));
            }
            
        }
        
        if(id == 0){
            res.nodes = shared.totalNodes();
        }
        res.ponder = (best == prevBest) ? ponderMove : Move{};
        if(id == 0 && res.ponder == Move{} && (best != Move{})){
            board.makeMove(best);
            auto tt = table->probeTT(board.hashKey(), 0);
            if(tt.hit && board.isPsuedoLegal(tt.move) && board.isLegal(tt.move)){
                res.ponder = tt.move;
            }
            board.unmakeMove(best);
        }
        
        res.best = best;
        res.score = lastScore;
        res.depth = info.completedDepth;
        if(id == 0){  
            while(shared.pondering && !shared.stop)
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            shared.stop = true;
        }
        
        return res;
    }

    SearchResult Searcher::search(const Board& root, const SearchLimits& limits){
        shared.limits = limits;
        shared.stop = false;
        setPosition(root);
        return start();
    }



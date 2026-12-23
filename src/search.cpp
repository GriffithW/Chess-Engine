
#include "search.h"
#include <cstring>
#include <memory>
#include "movepicker.h"
constexpr int INF  = 1'000'000;



namespace search {
    namespace {
        int contHist[12][64][12][64];
        int captHist[12][64][6];
        int history[2][64][64]{};
        constexpr int MVV[6] = { 100, 300, 320, 500, 900, 0 };
        constexpr int CORR_SIZE = 16384;
        constexpr int CORR_GRAIN = 256;
        constexpr int CORR_MAX = 64 * CORR_GRAIN;
        int corrHist[2][CORR_SIZE];

        int correctEval(const Board& board, int rawEval){
            int c = (board.sideToMove() == WHITE) ? 0 : 1;
            int corr = corrHist[c][board.pawnKey() & (CORR_SIZE - 1)];
            return rawEval + corr / CORR_GRAIN;
        }

        void updateCorrection(const Board& board, int depth, int bestScore, int rawEval){
            int c = (board.sideToMove() == WHITE) ? 0 : 1;
            int& entry = corrHist[c][board.pawnKey() & (CORR_SIZE - 1)];

            int diff = (bestScore - rawEval) * CORR_GRAIN;
            int weight = std::min(depth + 1, params.corrWeightMax);
            entry = (entry * (256 - weight) + diff * weight) / 256;
            entry = std::clamp(entry, -CORR_MAX, CORR_MAX);
        }
    }
    void clearHistory(){
        std::memset(contHist, 0, sizeof(contHist));
        std::memset(corrHist, 0, sizeof(corrHist));
        std::memset(history, 0, sizeof(history));
        std::memset(captHist, 0, sizeof(captHist));
    }
    int pieceIndex(int color, int type){ return (color == WHITE ? 0 : 6) + type;}

    int getCaptHist(int piece, int color, int to, int victim){
        return captHist[pieceIndex(color, piece)][to][victim];
    }

    int LMR_TABLE[64][256];
    void initLMR(){
        for(int d = 1; d < 64; d++){
            for(int m = 1; m < 256; m++){
                LMR_TABLE[d][m] = static_cast<int>(1024 * (params.lmrBase / 100.0 + std::log(d) * std::log(m) / (params.lmrDivisor / 100.0)));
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
    
    int scoreMoveQ(Board& board, const Move& m, const Move& ttMove){
        if(m == ttMove) return 1000;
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


    void gravity(int& h, int bonus){
        h += bonus - h * std::abs(bonus) / 16384;
    }
    
    bool isCapture(Move m) { return m.flag & (CAPTURE | EN_PASSANT); }

    int noisyScore(const Board& board, Move m){
        int score = ((m.flag & PROMOTION) && m.promotion == QUEEN) ? 100'000 : 0;
        if(!isCapture(m)) return score;
        int piece = pieceIndex(board.sideToMove(), board.pieceAt(m.from));
        int victim = (m.flag & EN_PASSANT) ? PAWN : board.pieceAt(m.to);
        return score + MVV[victim] * 16 + captHist[piece][m.to][victim] / params.captOrderDiv;
    }

    void updateCaptHist(const Board& board, Move m, int bonus){
        if (!isCapture(m)) return;
        int piece = pieceIndex(board.sideToMove(), board.pieceAt(m.from));
        int victim = (m.flag & EN_PASSANT) ? PAWN : board.pieceAt(m.to);
        gravity(captHist[piece][m.to][victim], bonus); 
    }

    int quietScore(const Board& board, Move m, const SearchInfo& info, int p1Piece, int p1To, int p2Piece, int p2To){
        int us = board.sideToMove();
        int c = (us == WHITE) ? 0 : 1;
        int piece = pieceIndex(us, board.pieceAt(m.from));

        int score = history[c][m.from][m.to];
        if(p1Piece >= 0) score += contHist[p1Piece][p1To][piece][m.to];
        if(p2Piece >= 0) score += contHist[p2Piece][p2To][piece][m.to];
        return score;
    }


    void updateQuietStats(SearchInfo& info, const Board& board, Move m, int bonus, int p1Piece, int p1To, int p2Piece, int p2To){
        int us = board.sideToMove();
        int c = (us == WHITE) ? 0 : 1;
        int piece = pieceIndex(us, board.pieceAt(m.from));

        gravity(history[c][m.from][m.to], bonus);
        if(p1Piece >= 0) gravity(contHist[p1Piece][p1To][piece][m.to], bonus);
        if(p2Piece >= 0) gravity(contHist[p2Piece][p2To][piece][m.to], bonus);
    }



    std::string pvString(const SearchInfo& info){
        std::string s;
        for(int i = 0; i < info.pvLength[0]; i++){
            if(i) s += ' ';
            s += moveToString(info.pvTable[0][i]);
        }
        return s;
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

    bool moveGivesCheck(const Board& board, Move m){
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
    
    int qsearchScore(Board& board){
        static SearchInfo info;
        info.nodes = 0;
        info.stopped = false;
        info.timeLimitMs = 0;
        static TranspositionTable tt;
        if(tt.empty()) tt.resize(1);
        return quiescence(board, -INF, INF, 0, info, tt);
    }
    int quiescence(Board& board, int alpha, int beta, int ply, SearchInfo& info, TranspositionTable& table){
        if ((info.nodes & 2047) == 0) checkTime(info);   // check the clock every 2048 nodes
        if (info.stopped) return 0;

        info.nodes++;
        bool inCheck = board.isCheck(board.sideToMove());


        int oldAlpha = alpha;
        Move ttMove{};
        Move best{};
        const uint64_t k = board.hashKey();
        const TranspositionTable::TTEntry e = table.slot(k);
        const bool ttHit = (e.key == k);

        if(ttHit){
            best = e.best;
            ttMove = e.best;
        }
        if(ply > 0 && ttHit){
            int s = scoreFromTT(e.score, ply);
            if(e.bound == EXACT)
                return std::clamp(s, alpha, beta);
            if(e.bound == LOWER && s >= beta)
                return beta;
            if(e.bound == UPPER && s <= alpha)
                return alpha;
        }

        int standpat;
        if(!inCheck){
            standpat = correctEval(board, board.nnueEval());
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
            scores[i] = scoreMoveQ(board, moves[i], ttMove);
        }

        for(int i = 0; i < moves.count; ++i){
            pickMove(moves, scores, i);
            Move m = moves[i];

            if(!inCheck && !board.seeGE(m, -params.qsSeeMargin)) continue;
            
            int victim = m.flag & EN_PASSANT ? PAWN : board.pieceAt(m.to);
            if(!inCheck && (m.flag & CAPTURE) &&  !(m.flag & PROMOTION) && standpat + PIECE_VALUES[victim] + params.deltaMargin < alpha)
                continue;
            int mover = board.sideToMove();
            board.makeMove(m);
            if(board.isCheck(mover)){
                board.unmakeMove(m);
                continue;
            }

            legal++;
            int score = -quiescence(board, -beta, -alpha, ply + 1, info, table);
            board.unmakeMove(m);
            if(info.stopped)
                return 0;
            if(score >= beta){
                uint64_t key = board.hashKey();
                if(!(ttHit && e.depth > 0))
                    table.push({key, m, scoreToTT(beta, ply), 0, LOWER}, key);
                return beta;
            }
            if(score > alpha){
                alpha = score;
                best = m;
            }

        }
        if(inCheck && legal == 0)  
            return -MATE + ply;

        uint64_t key = board.hashKey();
        Bound bound = alpha > oldAlpha ? EXACT : UPPER;
        if(!(ttHit && e.depth > 0))
            table.push({key, best, scoreToTT(alpha, ply), 0, bound}, key);
        return alpha;
    }

        template<bool DATAGEN>
    int negamaxImpl(Board& board, int depth, int alpha, int beta, int ply, SearchInfo& info, TranspositionTable& table, bool allowNull, Move excluded){
        info.pvLength[ply] = ply;
        if ((info.nodes & 2047) == 0) checkTime(info);   
        if (info.stopped) return 0;
        if(ply > 0 && (board.isRepetition() || board.isFiftyMoves())) return 0;
        if(ply >= MAX_PLY - 1) return board.nnueEval();

        if constexpr (DATAGEN){
            if(info.maxNodes <= info.nodes){
                info.stopped = true;
                return 0;
        }}

        bool pvNode = beta - alpha > 1;
        bool excluding = !(excluded == Move{});

        bool inCheck = board.isCheck(board.sideToMove());
        
        //check extension
        depth = inCheck ? depth + 1 : depth;

        if(depth <= 0) return quiescence(board, alpha, beta, ply, info, table);
        
        //Transpotion table look up
        Move ttMove{};
        Move best{};
        const uint64_t k = board.hashKey();
        const TranspositionTable::TTEntry e = table.slot(k);
        const bool ttHit = (e.key == k);

        if(ttHit){
            best = e.best;
            ttMove = e.best;
        }
        if(!pvNode && !excluding && ply > 0 && ttHit && e.depth >= depth){
            int s = scoreFromTT(e.score, ply);
            if(e.bound == EXACT)
                return std::clamp(s, alpha, beta);
            if(e.bound == LOWER && s >= beta)
                return beta;
            if(e.bound == UPPER && s <= alpha)
                return alpha;
        }
        
        info.nodes++;

        
        int rawEval = inCheck ? NO_EVAL : board.nnueEval();
        int staticEval = inCheck ? NO_EVAL : correctEval(board, rawEval);
        info.evalStack[ply] = staticEval;


        //razoring
        if(params.useRazoring && !inCheck && !excluding && ply > 0 && !pvNode && depth <= 3 && std::abs(alpha) < MATE - 1000 && staticEval + params.razorMargin * depth < alpha){
            int qs = quiescence(board, alpha, beta, ply, info, table);
            if(qs <= alpha)
                return qs;
            }
        //improving heuristic for pruning non improving lines
        int improving = false;
        if(!inCheck && ply >= 2 && info.evalStack[ply - 2] != NO_EVAL)
            improving = staticEval > info.evalStack[ply - 2];


        //reverse futility pruning
        
        if(!excluding && !pvNode && ply > 0 && depth <= 8 && !inCheck && std::abs(beta) < MATE - 1000 && staticEval - params.rfpMargin * depth + params.rfpImproving * improving >= beta){
            return beta;
        }


        //null move pruning
        int us = board.sideToMove();
        if(!pvNode && !excluding && allowNull && ply > 0 && depth >= 3 && beta < MATE - 1000 
                && board.hasNonPawnMaterial(us) && !inCheck && staticEval >= beta){
            info.doubleExt[ply + 1] = info.doubleExt[ply];
            int R = params.nullMoveReduction + depth / params.nmpDepthDiv + std::min((staticEval - beta) / params.nmpEvalDiv, params.nmpEvalMax);
            info.stackPiece[ply] = -1;
            NullUndo undo = board.makeNullMove();
            int score = -negamaxImpl<DATAGEN>(board, depth - R, -beta, -beta + 1, ply + 1, info, table, false);
            board.unmakeNullMove(undo);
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

        int prev1Piece = (ply >= 1) ? info.stackPiece[ply - 1] : -1;
        int prev1To    = (ply >= 1) ? info.stackTo[ply - 1]    : 0;
        int prev2Piece = (ply >= 2) ? info.stackPiece[ply - 2] : -1;
        int prev2To    = (ply >= 2) ? info.stackTo[ply - 2]    : 0;

        MovePicker picker(board, ttMove, info.killers[ply][0], info.killers[ply][1], ply,
                          info, prev1Piece, prev1To, prev2Piece, prev2To);
        //for late move pruning
        int quietMoves = 0;
        Move quietList[64];
        int quietsTried = 0;
        bool skipQuiets = false;
        
        Move captureList[32];
        int capturesTried = 0;
        if(!ttHit && depth >= 4) depth--;
        Move m;
        while(!((m = picker.next()) == Move{})){
            int mover = board.sideToMove();

            bool quiet = !(m.flag & CAPTURE) && !(m.flag & PROMOTION);

            if (skipQuiets && quiet) continue;

            if(m == excluded) continue;

            info.stackPiece[ply] = pieceIndex(us, board.pieceAt(m.from));
            info.stackTo[ply] = m.to;

            //static exchange evaluation pruning
            int threshhold = quiet ? -params.seeQuietMargin * depth : -params.seeCaptureMargin * depth * depth;
            if (legal > 0 && ply > 0 && !pvNode && alpha > -MATE + 1000 && depth <= 8 && !inCheck && !board.seeGE(m, threshhold)){
                    continue;
                }

            bool givesCheck = moveGivesCheck(board, m);

            int histScore = quiet ? quietScore(board, m, info, prev1Piece, prev1To, prev2Piece, prev2To) : 0;

            if(quiet){
                quietMoves++;


                //late move pruning / futility pruning /history pruning
                if(ply > 0 && !pvNode && !inCheck && !givesCheck && legal > 1 && alpha > -MATE + 1000){
                    bool lmp = depth <= 3 && quietMoves > (params.lmpBase * 100 + params.lmpMult * depth * depth) / (improving ? 100  : params.lmpImpDiv);
                    bool fp = params.useFP && depth <= 8 && staticEval + params.fpBase + params.fpMult * depth <= alpha;
                    
                    if(lmp || fp ){
                        skipQuiets = true;
                        picker.skipQuiets();
                        continue;
                    }
                    if(params.useHistoryPruning && depth <= 4 && histScore < -params.histPruneMargin * depth)
                        continue;
                }
            }
            int extension = 0;
            if(m == ttMove && !excluding && ply > 0 && depth >= 8 && ttHit
               && e.depth >= depth - 3 && (e.bound == LOWER || e.bound == EXACT)){
                int ttScore = scoreFromTT(e.score, ply);
                if(std::abs(ttScore) < MATE - 1000){
                    int singularBeta = ttScore - params.seBetaMult * depth / 16;
                    int singularDepth = (depth - 1) / 2;
                    int s = negamaxImpl<DATAGEN>(board, singularDepth, singularBeta - 1, singularBeta,
                                                 ply, info, table, false, ttMove);
                    if(info.stopped) return 0;
                    if(s < singularBeta){
                        extension = 1;
                        if(params.useExtensions && !pvNode && info.doubleExt[ply] < params.doubleExtLimit){
                            int db = singularBeta - params.doubleMargin;
                            int s2 = negamaxImpl<DATAGEN>(board, singularDepth, db - 1, db, ply, info, table, false, ttMove);
                            if(info.stopped) return 0;
                            if(s2 < db) extension = 2;
                        }
                    }else if(singularBeta >= beta){
                        return beta;   // multi-cut
                    }
                    else if(params.useExtensions && ttScore >= beta)
                        extension = -1;
                }
            }
            info.doubleExt[ply + 1] = info.doubleExt[ply] + (extension >= 2); 
            info.stackPiece[ply] = pieceIndex(us, board.pieceAt(m.from));
            info.stackTo[ply] = m.to;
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
                score = -negamaxImpl<DATAGEN>(board, newDepth, -beta, -alpha, ply + 1, info, table);
            }else{
                

                int R = 0;
                if(depth >= 3 && legal > 3 && quiet && !inCheck && !givesCheck){
                    R = LMR_TABLE[std::min(depth, 63)][std::min(legal, 255)];
                    R -= histScore * 1024 / params.lmrHistDiv;
                    R -= pvNode * params.lmrPv;
                    if(!improving)
                        R += params.lmrImproving;
                    R = std::clamp(R / 1024, 0, newDepth - 1);
                }

                score = -negamaxImpl<DATAGEN>(board, newDepth - R, -alpha - 1, -alpha, ply + 1, info, table);

                if( score > alpha && R > 0)
                    score = -negamaxImpl<DATAGEN>(board, newDepth, -alpha - 1, -alpha, ply + 1, info, table);

                if(score > alpha && score < beta)
                    score = -negamaxImpl<DATAGEN>(board, newDepth, -beta, -alpha, ply + 1, info, table);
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


                int bonus = std::min(params.histMult * depth - params.histOffset, params.histMax);
                int malus = std::min(params.histMalusMult * depth - params.histMalusOffset, params.histMalusMax);
                int cBonus = std::min(params.captHistMult * depth - params.captHistOffset, params.captHistMax);
                if(quiet){
                    if(ply < MAX_PLY) storeKiller(info, ply, m);
                    updateQuietStats(info, board, m, bonus, prev1Piece, prev1To, prev2Piece, prev2To);
                    for(int j = 0; j < quietsTried; j++)
                        updateQuietStats(info, board, quietList[j], -malus, prev1Piece, prev1To, prev2Piece, prev2To);
                }
                else{
                    updateCaptHist(board, m, cBonus);
                }
                for(int j = 0; j < capturesTried; j++){
                    updateCaptHist(board, captureList[j], -cBonus);
                }

                if(!excluding && !inCheck && quiet && beta > staticEval && std::abs(beta) < MATE - 1000)
                    updateCorrection(board, depth, beta, rawEval);

                if(!excluding)
                    table.push({board.hashKey(), m, scoreToTT(beta, ply), depth, LOWER}, board.hashKey());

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
                updateCorrection(board, depth, alpha, rawEval);
            }
        }
        const uint64_t key = board.hashKey();
        Bound bound = alpha > oldAlpha ? EXACT : UPPER;

        if(!excluding)
            table.push({key, best, scoreToTT(alpha, ply), depth, bound}, key);

        return alpha;
    }



        template<bool DATAGEN>
    Move searchImpl(Board& board, int softMs, int hardMs, int maxDepth, TranspositionTable& table, uint64_t* nodesOut, int maxNodes, int* evalOut){
        auto info = std::make_unique<SearchInfo>();
        info->start = std::chrono::steady_clock::now();
        info->timeLimitMs = hardMs;
        if constexpr (DATAGEN){
            info->maxNodes = maxNodes;
        }
        int lastScore = 0;
        Move best{};
        int stability = 0;
        Move prevBest{};
        double softLimit = softMs / 2.0;
        for(int i = 1; i <= maxDepth; ++i){
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - info->start).count();

            if(info->canStop && softMs > 0 && elapsed > softLimit) break;  
            int delta = params.aspirationWindow;
            int alpha = i <= 5 ? -INF : lastScore - delta;
            int beta = i <= 5 ? INF : lastScore + delta;
            int score;
            while(true){
                info->doubleExt[0] = 0;
                score = negamaxImpl<DATAGEN>(board, i, alpha, beta, 0, *info, table);
                if(info->stopped) break;
                delta = delta * params.aspGrowth / 100;
                if(score <= alpha && alpha > -INF) alpha = delta > 1000 ? -INF : score - delta;
                else if(score >= beta ) beta = delta > 1000 ? INF : score + delta;
                else break;
            }
            
            if(info->stopped) {
                if(i > 1){ 
                best = info->bestMove; 
                if constexpr (!DATAGEN){
                    if (info->pvLength[0] > 0){
                        std::cout << "info depth " << i << " score " << scoreToUci(info->rootScore) << " nodes " << info->nodes << " pv " 
                            << pvString(*info) << std::endl;}
                }
                }
                break;
            }

            best = info->bestMove;
            info->canStop = true;
            lastScore = score;
            if constexpr (!DATAGEN){
                std::cout << "info depth " << i << " score " << scoreToUci(score) << " nodes " << info->nodes << " pv " 
                            << pvString(*info) << std::endl;
            }
            if(best == prevBest) stability = std::min(stability + 1, 4);
            else stability = 0;
            prevBest = best;
            if(i >= 6 && softMs > 0){
                double bestFraction = static_cast<double>(info->rootNodes[best.from][best.to]) / std::max<uint64_t>(info->nodes, 1);
                double nodeScale = (1.5 - bestFraction) * 1.35;

                static constexpr double STABILITY[5] = {2.2, 1.6, 1.3, 1.1, 0.9};
                softLimit = std::min<double>(softMs / 2.0 * nodeScale * STABILITY[stability], hardMs);
            }
        }
        if(nodesOut) *nodesOut = info->nodes;
        if constexpr (DATAGEN){
            *evalOut = lastScore;
        }
        return best;
    }

    template Move searchImpl<false>(Board&, int, int, int, TranspositionTable&, uint64_t*, int, int*);
    template Move searchImpl<true>(Board&, int, int, int, TranspositionTable&, uint64_t*, int, int*);
    template int negamaxImpl<false>(Board&, int, int, int, int, SearchInfo&, TranspositionTable&, bool, Move);
    template int negamaxImpl<true>(Board&, int, int, int, int, SearchInfo&, TranspositionTable&, bool, Move);
}

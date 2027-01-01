#include "history.h"
#include "search.h"
#include <algorithm>
#include <cstring>
    
    int History::correctEval(int rawEval, int piece, int to){
        int c = (board.sideToMove() == WHITE) ? 0 : 1;
        const auto& P = search::params;
        int pawn = corrHist[c][board.pawnKey() & (CORR_SIZE - 1)];
        int np = nonPawnCorrHist[c][0][board.nonPawnKey(WHITE) & (CORR_SIZE - 1)]
               + nonPawnCorrHist[c][1][board.nonPawnKey(BLACK) & (CORR_SIZE - 1)];
        int cont = piece >= 0 ? contCorrHist[piece][to] : 0;
        int corr = pawn * P.corrPawnWeight + np * P.corrNonPawnWeight + cont * P.corrContWeight;
        return std::clamp(rawEval + corr / (CORR_GRAIN * 100), -TB_WIN_SCORE + 1, TB_WIN_SCORE - 1);
    }
    
    void History::updateCorrection(int depth, int bestScore, int rawEval, int piece, int to){
        int c = (board.sideToMove() == WHITE) ? 0 : 1;
        int diff = (bestScore - rawEval) * CORR_GRAIN;
        int weight = std::min(depth + 1, search::params.corrWeightMax);

        auto update = [&](int& e){
            e = (e * (256 - weight) + diff * weight) / 256;
            e = std::clamp(e, -CORR_MAX, CORR_MAX);
        };
        update(corrHist[c][board.pawnKey() & (CORR_SIZE - 1)]);
        update(nonPawnCorrHist[c][0][board.nonPawnKey(WHITE) & (CORR_SIZE - 1)]);
        update(nonPawnCorrHist[c][1][board.nonPawnKey(BLACK) & (CORR_SIZE - 1)]);
        if(piece >= 0) update(contCorrHist[piece][to]);
    }

    int History::getCaptHist(int piece, int color, int to, int victim) const {
        return captHist[pieceIndex(color, piece)][to][victim];
    }

    void History::gravity(int& h, int bonus){
        h += bonus - h * std::abs(bonus) / search::params.histGravityDiv;
    }


    int History::noisyScore(Move m) const {
        int score = ((m.flag & PROMOTION) && m.promotion == QUEEN) ? 100'000 : 0;
        if(!isCapture(m)) return score;
        int piece = pieceIndex(board.sideToMove(), board.pieceAt(m.from));
        int victim = (m.flag & EN_PASSANT) ? PAWN : board.pieceAt(m.to);
        return score + MVV[victim] * 16 + captHist[piece][m.to][victim] / search::params.captOrderDiv;
    }

    
    void History::updateCaptHist(Move m, int bonus){
        if (!isCapture(m)) return;
        int piece = pieceIndex(board.sideToMove(), board.pieceAt(m.from));
        int victim = (m.flag & EN_PASSANT) ? PAWN : board.pieceAt(m.to);
        gravity(captHist[piece][m.to][victim], bonus); 
    }

    int History::quietScore(Move m, const StackEntry* ss) const{
        int us = board.sideToMove();
        int c = (us == WHITE) ? 0 : 1;
        int piece = pieceIndex(us, board.pieceAt(m.from));
        int fa = (ss->threatened >> m.from) & 1;
        int ta = (ss->threatened >> m.to) & 1;
        int score = history[c][m.from][m.to][fa][ta];
        if((ss - 1)->piece >= 0) score += contHist[(ss - 1)->piece][(ss - 1)->to][piece][m.to];
        if((ss - 2)->piece >= 0) score += contHist[(ss - 2)->piece][(ss - 2)->to][piece][m.to];
        return score;
    }


    void History::updateQuietStats(Move m, int bonus, StackEntry* ss){
        int us = board.sideToMove();
        int c = (us == WHITE) ? 0 : 1;
        int piece = pieceIndex(us, board.pieceAt(m.from));
        int fa = (ss->threatened >> m.from) & 1;
        int ta = (ss->threatened >> m.to) & 1;
        gravity(history[c][m.from][m.to][fa][ta], bonus);
        if((ss - 1)->piece >= 0) gravity(contHist[(ss - 1)->piece][(ss - 1)->to][piece][m.to], bonus);
        if((ss - 2)->piece >= 0) gravity(contHist[(ss - 2)->piece][(ss - 2)->to][piece][m.to], bonus);
    }

        

    void History::clearHistory(){
        std::memset(contHist, 0, sizeof(contHist));
        std::memset(captHist, 0, sizeof(captHist));
        std::memset(history,  0, sizeof(history));
        std::memset(corrHist, 0, sizeof(corrHist));
        std::memset(nonPawnCorrHist, 0, sizeof(nonPawnCorrHist));
        std::memset(contCorrHist, 0, sizeof(contCorrHist));
    }
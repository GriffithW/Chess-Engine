#include "evaluate.h"
#include "attacks.h"
#include "features.h"
#include "weights.h"
#include "bitboard.h"
namespace evaluate{
    constexpr int PIECE_VALUES[6] = { 100, 320, 330, 500, 900, 0};

                    //half open, fully open
    //rook open file: {20, 10},  {40, 15}
    // int evaluate(const Board& board){
    //     int score = 0;
    //     for(int p = PAWN; p <= QUEEN; ++p){
    //         score += PIECE_VALUES[p] * (popcount(board.getPieceType(p, WHITE)) - popcount(board.getPieceType(p, BLACK)));
    //     }

    //     return board.sideToMove() == WHITE ? score : -score;
    // }

    // eval.cpp
    
    Bitboard PASSED_MASK[2][64];
    void initPassedMasks(){
        for(int sq = 0; sq < 64; sq++){
            int row = sq / 8, file = sq % 8;

            Bitboard files = FILES[file];
            if(file > 0) files |= FILES[file - 1];
            if(file < 7) files |= FILES[file + 1];

            Bitboard aheadWhite = 0, aheadBlack = 0;
            for(int r = 0; r < row; r++) aheadWhite |= ROWS[r];
            for(int r = row + 1; r < 8; r++) aheadBlack |= ROWS[r];

            PASSED_MASK[0][sq] = files & aheadWhite;
            PASSED_MASK[1][sq] = files & aheadBlack;
        }
    }
    constexpr int PHASE_INC[6] = { 0, 1, 1, 2, 4, 0 };

    // {mg, eg} weight of feature i
    constexpr const int* W(int i) { return WEIGHTS[i]; }


    template<bool TRACE>
    void evalPassedPawns(const Board& board, int side, int mg[2], int eg[2], Trace* trace){
        int us = side == 0 ? WHITE : BLACK;
        int them = side == 0 ? BLACK : WHITE;

        Bitboard enemyPawns = board.getPieceType(PAWN, them);

        Bitboard pawns = board.getPieceType(PAWN, us);

        while(pawns){
            int p = getLSB(pawns);
            clearBit(pawns, p);

            if(PASSED_MASK[side][p] & enemyPawns) continue;
            int row = p / 8;
            int r = side == 0 ? 7 - row : row;

            mg[side] += W(feat::PASSED + r)[0];
            eg[side] += W(feat::PASSED + r)[1];
            if constexpr (TRACE){
                int sign = side == 0 ? 1 : -1;
                trace->coef[feat::PASSED + r] += sign;
            }
        }
    }

    constexpr int ATTACK_WEIGHT[6] = { 0, 2, 2, 3, 5, 0 };
    template<bool TRACE>
    void evalKingSafety(const Board& board, int side, int mg[2], int eg[2], Trace* trace){
        int us = side == 0 ? WHITE : BLACK;
        int them = side == 0 ? BLACK : WHITE;
        int ksq = getLSB(board.getPieceType(KING, us));
        int krow = ksq / 8, kfile = ksq % 8;
        Bitboard ourPawns = board.getPieceType(PAWN, us);
        Bitboard allPawns = board.getPieceType(PAWN, them) | ourPawns;
        int sign = side == 0 ? 1 : -1;
        int forward = side == 0 ? -1 : 1;
        for(int f = std::max(0, kfile - 1); f <= std::min(7, kfile + 1); f++){
            for(int step = 1; step <= 2; step++){
                int r = krow + forward * step;
                if(r >= 0 && r < 8 && hasPiece(ourPawns, r * 8 + f)){
                    //king shielding
                    mg[side] += W(feat::SHIELD + step - 1)[0];
                    eg[side] += W(feat::SHIELD + step - 1)[1];
                    if constexpr (TRACE){
                        trace->coef[feat::SHIELD + step - 1] += sign;
                    }
                }
            }
            //open files near king
            if(!(FILES[f] & ourPawns)){
                int open = !(FILES[f] & allPawns);   // 0 = semi-open, 1 = fully open
                mg[side] += W(feat::OPENFILE + open)[0];
                eg[side] += W(feat::OPENFILE + open)[1];
                if constexpr (TRACE){
                    trace->coef[feat::OPENFILE + open] += sign;
                }
            }
        }
        // attacks on the king zone are counted in the mobility loop of evaluateImpl
    }

    template<bool TRACE>
    void evalRookInOpenFile(const Board& board, int side, int mg[2], int eg[2], Trace* trace, int sq, Bitboard ourPawns, Bitboard theirPawns){
        int us = side == 0 ? WHITE : BLACK;
        int them = side == 1 ? WHITE : BLACK;

        int f = sq % 8;
        if(!(ourPawns & FILES[f])){
            int open = !(FILES[f] & theirPawns); 
            mg[side] += W(feat::OPENROOKFILE + open)[0];
            eg[side] += W(feat::OPENROOKFILE + open)[1];
            if constexpr (TRACE){
                int sign = side == 0 ? 1 : -1;
                trace->coef[feat::OPENROOKFILE + open] += sign;
            }
        }
    }

    bool insufficientMaterial(const Board& board) {
        int count = popcount(board.occupied());
        if(count > 4) return false;              // almost every position exits here
        if(count == 2) return true;              // king vs king

        auto both = [&](int type){
            return board.getPieceType(type, WHITE) | board.getPieceType(type, BLACK);
        };

        if(count == 3) return both(KNIGHT) | both(BISHOP);   // one knight or bishop
        if(popcount(board.getPieceType(KNIGHT, WHITE)) == 2
        || popcount(board.getPieceType(KNIGHT, BLACK)) == 2) return true;
        // four pieces: each side has one bishop, both on the same colour squares
        constexpr Bitboard LIGHT = 0xAA55AA55AA55AA55ULL;
        Bitboard wb = board.getPieceType(BISHOP, WHITE);
        Bitboard bb = board.getPieceType(BISHOP, BLACK);
        return wb && bb && (bool(wb & LIGHT) == bool(bb & LIGHT));
    }
    Bitboard getMobilityArea(const Board& board, int side, Bitboard theirPawns){
        int us = side == 0 ? WHITE : BLACK;
        int them = side == 1 ? WHITE : BLACK;
        Bitboard pawnAttacks = 0;
        pawnAttacks = (them == WHITE)
            ? ((theirPawns >> 7) & ~FILE_A) | ((theirPawns >> 9) & ~FILE_H)
            : ((theirPawns << 9) & ~FILE_A) | ((theirPawns << 7) & ~FILE_H);
        Bitboard ourPieces = board.occupiedColor(us);
        Bitboard mArea = pawnAttacks | ourPieces;

        return ~mArea;
    }

    template<bool TRACE>
    int evaluateImpl(const Board& board, Trace *trace) {
        if(insufficientMaterial(board)) return 0;
        int mg[2] = { 0, 0 }, eg[2] = { 0, 0 };
        int phase = 0;
        Bitboard occ = board.occupied();

        //tempo check
        int stm = board.sideToMove() == WHITE ? 0 : 1;
        mg[stm] += W(feat::TEMPO)[0];
        eg[stm] += W(feat::TEMPO)[1];
        if constexpr (TRACE) trace->coef[feat::TEMPO] += (stm == 0) ? 1 : -1;

        // king zone of each side: the king's square and the squares around it
        Bitboard kingZone[2];
        for (int s = 0; s < 2; s++) {
            int ksq = getLSB(board.getPieceType(KING, s == 0 ? WHITE : BLACK));
            kingZone[s] = attacks::king(ksq) | intToBitPos(ksq);
        }
        // attackers[s], units[s]: how hard side s attacks the enemy king
        int attackers[2] = { 0, 0 }, units[2] = { 0, 0 };

        for (int side = 0; side < 2; side++) {
            evalKingSafety<TRACE>(board, side, mg, eg, trace);
            evalPassedPawns<TRACE>(board, side, mg, eg, trace);
            int color = (side == 0) ? WHITE : BLACK;
            int sign = (side == 0) ? 1 : -1;
            
            Bitboard theirPawns = board.getPieceType(PAWN, color == WHITE ? BLACK : WHITE);
            Bitboard ourPawns = board.getPieceType(PAWN, color);
            Bitboard mobilityArea = getMobilityArea(board, side, theirPawns);
            for (int t = PAWN; t <= KING; t++) {
                Bitboard bb = board.getPieceType(t, color);
                if(t == BISHOP){
                    if(popcount(bb) >= 2){
                        mg[side] += W(feat::BISHOP_PAIR)[0];
                        eg[side] += W(feat::BISHOP_PAIR)[1];
                        if constexpr (TRACE) trace->coef[feat::BISHOP_PAIR] += sign;
                    }
                }
                while (bb) {
                    int sq = getLSB(bb);
                    clearBit(bb, sq);

                    if (t == ROOK) evalRookInOpenFile<TRACE>(board, side, mg, eg, trace, sq, ourPawns, theirPawns);

                    int idx = (side == 0) ? sq : (sq ^ 56);   // mirror for black
                    mg[side] += W(feat::MATERIAL + t)[0] + W(feat::PST + t * 64 + idx)[0];
                    eg[side] += W(feat::MATERIAL + t)[1] + W(feat::PST + t * 64 + idx)[1];
                    phase += PHASE_INC[t];
                    
                    if(t > PAWN && t < KING){
                        Bitboard att = (t == KNIGHT) ? attacks::knight(sq)
                            : (t == BISHOP)  ? attacks::bishop(occ, sq)
                            : (t == ROOK)    ? attacks::rook(occ, sq)
                            :                  attacks::queen(occ, sq);
                        int hits = popcount(att & kingZone[1 - side]);
                        if (hits) {
                            attackers[side]++;
                            units[side] += ATTACK_WEIGHT[t] * hits;
                        }

                        int n = popcount(att & mobilityArea);
                        int f = feat::MOBILITY + feat::MOB_OFFSET[t] + n;
                        mg[side] += W(f)[0];
                        eg[side] += W(f)[1];
                        if constexpr (TRACE) trace->coef[f] += sign;
                    
                    }
                    if constexpr (TRACE) {
                        trace->coef[feat::MATERIAL + t] += sign;
                        trace->coef[feat::PST + t * 64 + idx] += sign;
                    }
                }
            }
        }

        // king attack: side s attacks, so the penalty goes to the defender 1 - s
        for (int s = 0; s < 2; s++) {
            if (attackers[s] >= 2) {
                int f = feat::KING_ATTACK + std::min(units[s], feat::KA_MAX);
                mg[s] += W(f)[0];
                eg[s] += W(f)[1];
                if constexpr (TRACE) {
                    trace->coef[f] += (s == 0) ? 1 : -1;
                }
            }
        }

        int us   = (board.sideToMove() == WHITE) ? 0 : 1;
        int them = 1 - us;
        int mgScore = mg[us] - mg[them];
        int egScore = eg[us] - eg[them];

        int mgPhase = std::min(phase, 24);   // promotions can push phase above 24
        if constexpr (TRACE) trace->phase = mgPhase;
        int egPhase = 24 - mgPhase;
        return (mgScore * mgPhase + egScore * egPhase) / 24;
    }

    // evaluateImpl is a template defined here, so other files need these copies made here
    template int evaluateImpl<false>(const Board&, Trace*);
    template int evaluateImpl<true>(const Board&, Trace*);
}



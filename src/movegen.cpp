#include "movegen.h"
#include "attacks.h"

namespace movegen {
    namespace {

        enum {ALL, QUEEN_ONLY, NONQUEEN};

        
        Bitboard getValidAttacks(const Board& board,  Bitboard attacks){
            return ~board.occupiedColor(board.sideToMove()) & attacks;
        }

        Bitboard findCaptures(const Board& board, Bitboard attacks){
            int color = board.sideToMove() == WHITE ? BLACK : WHITE;
            return board.occupiedColor(color) & attacks;
        }
        
        void movePiecesType(const Board& board, MoveList& moves, int piece){
            Bitboard p = board.getPieceType(piece, board.sideToMove());
            
            while(p){
                int pos = getLSB(p);
                clearBit(p, pos);
                Bitboard attacks = attacks::getAttackType(piece, pos, board.occupied());
                attacks = getValidAttacks(board, attacks);
                attacks ^= piece == KING ? attacks & board.getColorsAttacks(board.sideToMove() == WHITE ? BLACK : WHITE) : 0;
                
                while(attacks){
                    int a = getLSB(attacks);
                    clearBit(attacks, a);

                    int flag = hasPiece(board.occupied(), a) ? CAPTURE : QUIET;

                    moves.addMove({pos, a, flag, 0});
                }
            }
        }

        void movePiecesTypeQuiet(const Board& board, MoveList& moves, int piece){
            Bitboard p = board.getPieceType(piece, board.sideToMove());
            
            while(p){
                int pos = getLSB(p);
                clearBit(p, pos);
                Bitboard attacks = attacks::getAttackType(piece, pos, board.occupied());
                attacks &= ~board.occupied();
                if(piece == KING) attacks &= ~board.getColorsAttacks(board.sideToMove() == WHITE ? BLACK : WHITE);
                
                while(attacks){
                    int a = getLSB(attacks);
                    clearBit(attacks, a);

                    int flag = QUIET;

                    moves.addMove({pos, a, flag, 0});
                }
            }
        }

        void addPawnMove(MoveList& moves, int from, int to, int flag, int color) {
            Bitboard backRank = color == WHITE ? RANK_8 : RANK_1;

            if (intToBitPos(to) & backRank) {
                for (int piece : {QUEEN, ROOK, BISHOP, KNIGHT})
                    moves.addMove({from, to, flag | PROMOTION, piece});
            } else {
                moves.addMove({from, to, flag});
            }
        }
        void addPawnMoveQueenPromoOnly(MoveList& moves, int from, int to, int flag, int color) {
            Bitboard backRank = color == WHITE ? RANK_8 : RANK_1;

            if (intToBitPos(to) & backRank) {
                moves.addMove({from, to, flag | PROMOTION, QUEEN});
            } else {
                moves.addMove({from, to, flag});
            }
        }
        void addPawnMoveNonQueenPromoOnly(MoveList& moves, int from, int to, int flag, int color) {
            Bitboard backRank = color == WHITE ? RANK_8 : RANK_1;

            if (intToBitPos(to) & backRank) {
                for (int piece : {ROOK, BISHOP, KNIGHT})
                    moves.addMove({from, to, flag | PROMOTION, piece});
            } else {
                moves.addMove({from, to, flag});
            }
        }

        void pushWhitePawns(const Board& board, MoveList& moves, Bitboard pawns, bool nonQueenOnly = false){
            Bitboard empty = ~board.occupied();
            Bitboard single = (pawns >> 8) & empty;
            Bitboard dbl = ((single & RANK_3) >> 8) & empty;

            while(single){
                int to = getLSB(single);
                clearBit(single, to);
                int from = to + 8;
                if(nonQueenOnly)
                    addPawnMoveNonQueenPromoOnly(moves, from, to, QUIET, WHITE);
                else
                    addPawnMove(moves, from, to, QUIET, WHITE);
            }

            while(dbl){
                int to = getLSB(dbl);
                clearBit(dbl, to);
                int from = to + 16;

                moves.addMove({from, to, DOUBLE_PUSH});
            }
        }
        void findPawnCaptures(const Board& board, MoveList& moves, Bitboard pawns){
            while(pawns){
                int pos = getLSB(pawns);
                clearBit(pawns, pos);
                Bitboard attacks = attacks::pawn(pos, board.sideToMove());
                Bitboard ep = board.getEnPassant() == -1 ? 0 : intToBitPos(board.getEnPassant()) & attacks;

                attacks = findCaptures(board, attacks);

                attacks |= ep;

                while(attacks){
                    int a = getLSB(attacks);
                    clearBit(attacks, a);
                    int from = pos;
                    int to = a;
                    int flag = hasPiece(ep, a) ? CAPTURE | EN_PASSANT : CAPTURE;
                    addPawnMove(moves, from, to, flag, board.sideToMove());
                }

            }
    }

        void pushBlackPawns(const Board& board, MoveList& moves, Bitboard pawns, bool nonQueenOnly = false){
            Bitboard empty = ~board.occupied();
            Bitboard single = (pawns << 8) & empty;
            Bitboard dbl = ((single & RANK_6) << 8) & empty;

            while(single){
                int to = getLSB(single);
                clearBit(single, to);
                int from = to - 8;

                if(nonQueenOnly)
                    addPawnMoveNonQueenPromoOnly(moves, from, to, QUIET, BLACK);
                else
                    addPawnMove(moves, from, to, QUIET, BLACK);
            }

            while(dbl){
                int to = getLSB(dbl);
                clearBit(dbl, to);
                int from = to - 16;

                moves.addMove({from, to, DOUBLE_PUSH});
            }
        }
        void findPawnPromotions(){}
        void findAllPawnMoves(const Board& board, MoveList& moves){
            Bitboard pawns = board.getPieceType(PAWN, board.sideToMove());

            if(board.sideToMove() == WHITE)
                pushWhitePawns(board, moves, pawns);
            else
                pushBlackPawns(board, moves, pawns);
            
            findPawnCaptures(board, moves, pawns);
        }
    }
    

    void findPieceCaptures(const Board& board, MoveList& moves, bool queenPromosToo = false){
            int us = board.sideToMove();
            int them = board.sideToMove() == WHITE ? BLACK : WHITE;
            Bitboard pawns = board.getPieceType(PAWN, us);
            findPawnCaptures(board, moves, pawns);
            if(queenPromosToo){
                pawns &= us == WHITE ? ROWS[6] : ROWS[1];
                pawns = us == WHITE ? pawns >> 8 : pawns << 8;
                pawns &= ~board.occupied();
                while(pawns){
                    int to = getLSB(pawns);
                    int from = us == WHITE ? to + 8 : to - 8;
                    clearBit(pawns, to);
                    addPawnMoveQueenPromoOnly(moves, from, to, QUIET, us);
                }
            }
            for(int piece : {KING, QUEEN, ROOK, KNIGHT, BISHOP}){
                Bitboard pieces = board.getPieceType(piece, board.sideToMove());
                while(pieces){
                    int pos = getLSB(pieces);
                    clearBit(pieces, pos);

                    Bitboard attacks = attacks::getAttackType(piece, pos, board.occupied());

                    attacks = findCaptures(board, attacks);

                    while(attacks){
                        int a = getLSB(attacks);
                        clearBit(attacks, a);
                        moves.addMove({pos, a, CAPTURE, 0});
                    }
                }
            }
    }

    void findCastles(const Board& board, MoveList& moves){
        
        int rights = board.castlingRights();
        
        int kingRight = board.sideToMove() == WHITE ? WK_CASTLE : BK_CASTLE;
        int queenRight = board.sideToMove() == WHITE ? WQ_CASTLE : BQ_CASTLE;

        if(!(rights & (kingRight | queenRight))) return;

        Bitboard occupied = board.occupied();

        Bitboard queenEmpty = board.sideToMove() == WHITE ? WQ_EMPTY : BQ_EMPTY;
        Bitboard kingEmpty = board.sideToMove() == WHITE ? WK_EMPTY : BK_EMPTY;

        if((occupied & queenEmpty) && (kingEmpty & occupied)) return;

        int them = board.sideToMove() == WHITE ? BLACK : WHITE;
        Bitboard attacked = board.getColorsAttacks(them);

        Bitboard kingSafe = board.sideToMove() == WHITE ? WK_SAFE : BK_SAFE;
        Bitboard queenSafe = board.sideToMove() == WHITE ? WQ_SAFE : BQ_SAFE;

        int king = board.sideToMove() == WHITE ? 60 : 4;

        if((rights & kingRight) && !(kingEmpty & occupied) && !(kingSafe & attacked))
            moves.addMove({king, king + 2, CASTLE, 0});

        if((rights & queenRight) && !(queenEmpty & occupied) && !(queenSafe & attacked))
            moves.addMove({king, king - 2, CASTLE, 0});

    }

    void generateMoves(const Board& board, MoveList& moves, GenType type){

        switch(type){
            case CAPTURES_ONLY:
                findPieceCaptures(board, moves);
            break;

            case NOISY:
                findPieceCaptures(board, moves, true);
            break;

            case QUIETGEN:
                if(board.sideToMove() == WHITE)
                    pushWhitePawns(board, moves, board.getPieceType(PAWN, WHITE), true);
                else 
                    pushBlackPawns(board, moves, board.getPieceType(PAWN, BLACK), true);
                
                    findCastles(board, moves);
                    for(int piece : {KING, QUEEN, ROOK, KNIGHT, BISHOP})
                        movePiecesTypeQuiet(board, moves, piece);
            break;

            case ALL_MOVES:
            default:
                findAllPawnMoves(board,  moves);
                findCastles(board, moves);
                for(int piece : {KING, QUEEN, ROOK, KNIGHT, BISHOP}){
                    movePiecesType(board, moves, piece);
                }
        }
    }

}
#include "movegen.h"
#include "attacks.h"

namespace movegen {
    namespace {

        Bitboard getValidAttacks(const Board& board,  Bitboard attacks){
            return ~board.occupiedColor(board.sideToMove()) & attacks;
        }

        Bitboard findCaptures(const Board& board, Bitboard attacks){
            int color = board.sideToMove() == WHITE ? BLACK : WHITE;
            return board.occupiedColor(color) & attacks;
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

        void pushWhitePawns(const Board& board, MoveList& moves, Bitboard pawns){
            Bitboard empty = ~board.occupied();
            Bitboard single = (pawns >> 8) & empty;
            Bitboard dbl = ((single & RANK_3) >> 8) & empty;

            while(single){
                int to = getLSB(single);
                clearBit(single, to);
                int from = to + 8;

                addPawnMove(moves, from, to, QUIET, WHITE);
            }

            while(dbl){
                int to = getLSB(dbl);
                clearBit(dbl, to);
                int from = to + 16;

                moves.addMove({from, to, DOUBLE_PUSH});
            }
        }

        void pushBlackPawns(const Board& board, MoveList& moves, Bitboard pawns){
            Bitboard empty = ~board.occupied();
            Bitboard single = (pawns << 8) & empty;
            Bitboard dbl = ((single & RANK_6) << 8) & empty;

            while(single){
                int to = getLSB(single);
                clearBit(single, to);
                int from = to - 8;

                addPawnMove(moves, from, to, QUIET, BLACK);
            }

            while(dbl){
                int to = getLSB(dbl);
                clearBit(dbl, to);
                int from = to - 16;

                moves.addMove({from, to, DOUBLE_PUSH});
            }
        }

        void findAllPawnMoves(const Board& board, MoveList& moves){
            Bitboard pawns = board.getPieceType(PAWN, board.sideToMove());

            if(board.sideToMove() == WHITE)
                pushWhitePawns(board, moves, pawns);
            else
                pushBlackPawns(board, moves, pawns);
            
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
    }

    void generateMoves(const Board& board, MoveList& moves, GenType type){
        findAllPawnMoves(board,  moves);
    }
}
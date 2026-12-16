
#include "attacks.h"
#include "types.h"

namespace attacks {
    namespace {
        enum {NORTH, SOUTH, EAST, WEST, NORTHEAST, NORTHWEST, SOUTHEAST, SOUTHWEST};

        const int knightMoves[8][2] = { {1, 2}, {-1, 2}, {1, -2}, { -1, -2}, {2, 1}, {-2, 1}, {2, -1}, {-2, -1} };
        const int kingMoves[8][2] = { {1, 1}, {-1, 1}, {1, -1}, { -1, -1}, {1, 0}, {0, 1}, {-1, 0}, {0, -1} };
        const int pawnMovesUp[2][2] = { {1, 1}, {-1, 1} };
        const int pawnMovesDown[2][2] = { {1, -1}, {-1, -1} };
        const int rayMoves[8][2] = { {1, 0}, {-1, 0}, {0, 1}, { 0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1} };


        Bitboard knightTable[64];
        Bitboard kingTable[64];
        Bitboard pawnTable[2][64];
        Bitboard rays[8][64];

        void makeRayTable(){
            for(int i = 0; i < 64; ++i){
                for(int j = 0; j < 8; j++){
                    Coords coords = intToCoords(i);
                    coords.rank += rayMoves[j][0];
                    coords.file += rayMoves[j][1];
                    
                    while(validCoords(coords)){
                        int pos = coordsToInt(coords);
                        setBit(rays[j][i], pos);
                        coords.rank += rayMoves[j][0];
                        coords.file += rayMoves[j][1];
                    }
                }
            }
        }

        void makeKnightTable(){
            
            for(int i = 0; i < 64; ++i){
                for(int j = 0; j < 8; j++){
                    Coords coords = intToCoords(i);
                    coords.file += knightMoves[j][0];
                    coords.rank += knightMoves[j][1];
                    if(validCoords(coords)){
                        int pos = coordsToInt(coords);
                        setBit(knightTable[i], pos);
                    }
                }
            }
        }

        void makeKingTable(){

            for(int i = 0; i < 64; ++i){
                for(int j = 0; j < 8; j++){
                    Coords coords = intToCoords(i);
                    coords.file += kingMoves[j][0];
                    coords.rank += kingMoves[j][1];
                    if(validCoords(coords)){
                        int pos = coordsToInt(coords);
                        setBit(kingTable[i], pos);
                    }
                }
            }
        }

        void makePawnTable(){
            for(int i = 0; i < 64; ++i){
                for(int j = 0; j < 2; ++j){
                    Coords coords = intToCoords(i);
                    coords.file += pawnMovesUp[j][0];
                    coords.rank += pawnMovesUp[j][1];

                    if(validCoords(coords)){
                        int pos = coordsToInt(coords);
                        setBit(pawnTable[0][i], pos);
                    }

                    coords = intToCoords(i);
                    coords.file += pawnMovesDown[j][0];
                    coords.rank += pawnMovesDown[j][1];

                    if(validCoords(coords)){
                        int pos = coordsToInt(coords);
                        setBit(pawnTable[1][i], pos);
                    }
                }

            }
        }
        int isPositive(int dir){
            return dir == NORTH || dir == NORTHEAST || dir == NORTHWEST || dir == WEST;
        }
        Bitboard rayAttacks(Bitboard occupied, int pos, int dir){
                Bitboard attack = rays[dir][pos];
                Bitboard blockers = attack & occupied;
                int sign = isPositive(dir);
                int next = sign ? getMSB(blockers | 1) : getLSB(blockers | 1ULL<<63);
                attack ^= rays[dir][next];
                return attack;
            }

    }

    void init(){
        makeKnightTable();
        makeKingTable();
        makePawnTable();
        makeRayTable();

        // for(int i = 0; i < 64; ++i){
        //     Coords coords = intToCoords(i);
        //     std::cout << "rank: " << coords.rank + 1 << " file: " << char('A' + coords.file) << '\n';
        //     printBB(rayAttacks(1ULL << 61, i, EAST));
        // }
        
    }

    Bitboard knight(int pos){
        return knightTable[pos];
    }

    Bitboard king(int pos){
        return kingTable[pos];
    }

    Bitboard pawn(int pos, int color){
        return color == WHITE ? pawnTable[0][pos] : pawnTable[1][pos];
    }

    Bitboard bishop(Bitboard occupied, int pos){
        return rayAttacks(occupied, pos, NORTHWEST) | rayAttacks(occupied, pos, NORTHEAST) | rayAttacks(occupied, pos, SOUTHWEST) | rayAttacks(occupied, pos, SOUTHEAST);
    }

    Bitboard rook(Bitboard occupied, int pos){
        return rayAttacks(occupied, pos, WEST) | rayAttacks(occupied, pos, EAST) | rayAttacks(occupied, pos, SOUTH) | rayAttacks(occupied, pos, NORTH);
    }

    Bitboard queen(Bitboard occupied, int pos){
        return bishop(occupied, pos) | rook(occupied, pos);
    }

    //doesn't count opposing king as blocker
    Bitboard getColorsAttacks(const Board& board, int color){
        Bitboard attacks = 0;
        
        Bitboard pawns = board.getPieceType(PAWN, color);

        attacks |= color != WHITE ? (pawns << 9) & ~FILE_A | (pawns << 7) & ~FILE_H : (pawns >> 7) & ~FILE_H | (pawns >> 9) & ~FILE_A;
        
        Bitboard knights = board.getPieceType(KNIGHT, color);

        while(knights){
            int k = getLSB(knights);
            clearBit(knights, k);
            attacks |= knight(k);
        }
        int k = board.getPieceType(KING, color);
        attacks |= king(getLSB(k));

        Bitboard occupied = board.occupied();
        
        int otherKing = board.getPieceType(KING, board.sideToMove() == WHITE ? BLACK : WHITE);

        occupied ^= otherKing;

        Bitboard q = board.getPieceType(QUEEN, color);
        Bitboard diag = board.getPieceType(BISHOP, color) | q;
        Bitboard straight = board.getPieceType(ROOK, color) | q;

        while(diag){
            int d = getLSB(diag);
            clearBit(diag, d);
            attacks |= bishop(occupied, d);
        }

        while(straight){
            int s = getLSB(straight);
            clearBit(straight, s);
            attacks |= rook(occupied, s);
        }

        return attacks;
    }
}



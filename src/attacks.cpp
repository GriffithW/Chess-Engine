
#include "attacks.h"
#include "types.h"

namespace attacks {
    namespace {
        const int knightMoves[8][2] = { {1, 2}, {-1, 2}, {1, -2}, { -1, -2}, {2, 1}, {-2, 1}, {2, -1}, {-2, -1} };
        const int kingMoves[8][2] = { {1, 1}, {-1, 1}, {1, -1}, { -1, -1}, {1, 0}, {0, 1}, {-1, 0}, {0, -1} };

        Bitboard knightTable[64];
        Bitboard kingTable[64];
        Bitboard pawnTable[2][64];
        Bitboard rays[8][64];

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

    }

    void init(){
        makeKnightTable();
        makeKingTable();

        for(int i = 0; i < 64; ++i){
            Coords coords = intToCoords(i);
            std::cout << "rank: " << coords.rank + 1 << " file: " << char('A' + coords.file) << '\n';
            printBB(kingTable[i]);
        }
        
    }


}



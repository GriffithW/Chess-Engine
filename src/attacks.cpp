
#include "attacks.h"
#include "types.h"
#include <random>


namespace attacks {
    namespace {
        static Magic rookMagics[64], bishopMagics[64];
        static Bitboard rookTable[102400], bishopTable[5248];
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

        Bitboard slowBishop(Bitboard occupied, int pos){
            return rayAttacks(occupied, pos, NORTHWEST) | rayAttacks(occupied, pos, NORTHEAST) | rayAttacks(occupied, pos, SOUTHWEST) | rayAttacks(occupied, pos, SOUTHEAST);
        }

        Bitboard slowRook(Bitboard occupied, int pos){
            return rayAttacks(occupied, pos, WEST) | rayAttacks(occupied, pos, EAST) | rayAttacks(occupied, pos, SOUTH) | rayAttacks(occupied, pos, NORTH);
        }

        Bitboard slowQueen(Bitboard occupied, int pos){
            return bishop(occupied, pos) | rook(occupied, pos);
        }
    }

    void init(){
        makeKnightTable();
        makeKingTable();
        makePawnTable();
        makeRayTable();
        initMagic();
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
        return bishopMagics[pos].slice[bishopMagics[pos].index(occupied)];
    }

    Bitboard rook(Bitboard occupied, int pos){
        return rookMagics[pos].slice[rookMagics[pos].index(occupied)];
    }

    Bitboard queen(Bitboard occupied, int pos){
        return bishop(occupied, pos) | rook(occupied, pos);
    }

    void trim(Bitboard& a, int sq){
        if(sq / 8 != 0) a &= ~RANK_8;
        if(sq / 8 != 7) a &= ~RANK_1;
        if(sq % 8 != 0) a &= ~FILES[0];
        if(sq % 8 != 7) a &= ~FILES[7];
    }
    struct PRNG {
        uint64_t s;
        explicit PRNG(uint64_t seed) : s(seed) {}
        uint64_t next() {
            s ^= s >> 12;
            s ^= s << 25;
            s ^= s >> 27;
            return s * 0x2545F4914F6CDD1DULL;
        }
        uint64_t sparse() {return next() & next() & next(); }
    };

    bool tryMagic(Magic& m, Bitboard* subsets, Bitboard* attacks, Bitboard* used, int count, PRNG& rng){
        
        while(true){
            uint64_t mag = rng.sparse();
            if(popcount((m.mask * mag) >> 56) < 6) continue;
            std::fill(used, used + count, 0);
            m.magic = mag;
            bool valid = true;
            for(int i = 0; i < count; i++){
                int idx = m.index(subsets[i]);
                if(used[idx] == 0) used[idx] = attacks[i];
                else if(used[idx] == attacks[i]) continue;
                else if(used[idx] != attacks[i]){
                    valid = false;
                    break;
                }
            }
            if(valid){
                std::copy(used, used + count, m.slice);
                return true;
            }
        }
        return false;
    }


    void initRookMagic(PRNG& rng){
        static Bitboard subsets[4096] = {}, attacks[4096] = {}, used[4096] = {};
        Bitboard* slice = rookTable;
        for(int i = 0; i < 64; i++){
            Bitboard mask = slowRook(0, i);
            trim(mask, i);
            int n = popcount(mask);
            rookMagics[i].mask = mask;
            rookMagics[i].shift = 64 - n;
            rookMagics[i].slice = slice;
            Bitboard set = 0;
            int count = 0;
            do{
                subsets[count] = set;
                attacks[count] = slowRook(set, i);
                count++;
                set = (set - mask) & mask;
            }
            while(set != 0);
            tryMagic(rookMagics[i], subsets, attacks, used, count, rng);
            slice += count;
        }
    }

    void initBishopMagic(PRNG& rng){
        static Bitboard subsets[4096] = {}, attacks[4096] = {}, used[4096] = {};
        Bitboard* slice = bishopTable;
        for(int i = 0; i < 64; i++){
            Bitboard mask = slowBishop(0, i);
            trim(mask, i);
            int n = popcount(mask);
            bishopMagics[i].mask = mask;
            bishopMagics[i].shift = 64 - n;
            bishopMagics[i].slice = slice;
            Bitboard set = 0;
            int count = 0;
            do{
                subsets[count] = set;
                attacks[count] = slowBishop(set, i);
                count++;
                set = (set - mask) & mask;
            }
            while(set != 0);
            tryMagic(bishopMagics[i], subsets, attacks, used, count, rng);
            slice += count;
        }
    }

    void initMagic(){
        PRNG rng(0x1234567);
        initBishopMagic(rng);
        initRookMagic(rng);
    }
}



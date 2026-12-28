#pragma once
#include "types.h"
#include "board.h"

namespace attacks {
    void init();

    struct Magic {
        Bitboard mask;
        uint64_t magic;
        Bitboard* slice;
        int shift;
        int index(Bitboard occ) const {return int(((occ & mask) * magic) >> shift);}
    };

    
    Bitboard knight(int pos);

    Bitboard king(int pos);

    Bitboard pawn(int pos, int color);

    Bitboard bishop(Bitboard occupied, int pos);

    Bitboard rook(Bitboard occupied, int pos);

    Bitboard queen(Bitboard occupied, int pos);
    void initMagic();
    constexpr Bitboard getAttackType(int piece, int pos, Bitboard occupied = 0, int color = WHITE){
        switch(piece){
            case KNIGHT:
                return knight(pos);
                
            case KING: 
                return king(pos);
                
            case PAWN:
                return pawn(pos, color);
                
            case BISHOP:
                return bishop(occupied, pos);
                
            case ROOK:
                return rook(occupied, pos);

            case QUEEN:
                return queen(occupied, pos);
                
            default:
                return 0;
        }
    }

}
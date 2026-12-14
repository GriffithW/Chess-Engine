#pragma once
#include <bit>
#include <iostream>
#include "types.h"

constexpr Bitboard intToBitPos(int pos){ return 1ULL << pos;}

constexpr bool hasPiece(Bitboard b, int pos){ return b & intToBitPos(pos);}

constexpr void setBit(Bitboard& b, int pos){ b |= intToBitPos(pos);}

constexpr void clearBit(Bitboard& b, int pos){ b &= ~intToBitPos(pos);}

constexpr int popcount(Bitboard b){return std::popcount(b);}

constexpr int getLSB(Bitboard b){return std::countr_zero(b);}

inline void printBB(Bitboard b) {
    for (int rank = 7; rank >= 0; rank--) {
        for (int file = 0; file < 8; file++)
            std::cout << (hasPiece(b, rank * 8 + file) ? "1 " : ". ");
        std::cout << '\n';
    }
    std::cout << '\n';
}
#pragma once
#include <bit>
#include <iostream>
#include "types.h"
#include <string>
#include <vector>
constexpr int MATE = 100'000;
constexpr int TB_WIN_SCORE = MATE - 500;

constexpr Bitboard intToBitPos(int pos){ return 1ULL << pos;}

constexpr bool hasPiece(Bitboard b, int pos){ return b & intToBitPos(pos);}

constexpr void setBit(Bitboard& b, int pos){ b |= intToBitPos(pos);}

constexpr void clearBit(Bitboard& b, int pos){ b &= ~intToBitPos(pos);}

constexpr int popcount(Bitboard b){return std::popcount(b);}

constexpr int getLSB(Bitboard b){return std::countr_zero(b);}

constexpr int getMSB(Bitboard b){return 63 - std::countl_zero(b);}
constexpr bool isNoisy(Move m){ return m.flag & (CAPTURE | PROMOTION); }
constexpr int scoreToTT(int s, int ply)   { return s >  MATE - 1000 ? s + ply : s < -MATE + 1000 ? s - ply : s; }
constexpr int scoreFromTT(int s, int ply) { return s >  MATE - 1000 ? s - ply : s < -MATE + 1000 ? s + ply : s; }
constexpr int pieceIndex(int color, int type){ return (color == WHITE ? 0 : 6) + type;}
constexpr bool isCapture(Move m) { return m.flag & (CAPTURE | EN_PASSANT); }
constexpr int pIdx(int color) {return color == WHITE ? 0 : 1;} 
constexpr std::string squareName(int sq) {
        return { char('a' + sq % 8), char('0' + 8 - sq / 8) };   // a8 = 0 numbering
    }

constexpr std::string moveToString(Move m) {
    std::string s = squareName(m.from) + squareName(m.to); 

    if(m.flag & PROMOTION)
        s += "nbrq"[m.promotion - KNIGHT];
    return s;
    }
constexpr int PIECE_VALUES[6] = { 100, 320, 330, 500, 900, 0};
constexpr Bitboard RANK_1 = 0xFF00000000000000ULL;
constexpr Bitboard RANK_3 = 0x0000FF0000000000ULL;
constexpr Bitboard RANK_6 = 0x0000000000FF0000ULL;
constexpr Bitboard RANK_8 = 0x00000000000000FFULL;


constexpr Bitboard FILE_A = 0x0101010101010101ULL;

constexpr Bitboard FILE_H = FILE_A << 7;

constexpr Bitboard WK_SAFE = 0x7000000000000000ULL;
constexpr Bitboard WQ_SAFE = 0x1C00000000000000ULL;
constexpr Bitboard BK_SAFE = 0x0000000000000070ULL;
constexpr Bitboard BQ_SAFE = 0x000000000000001CULL;

constexpr Bitboard WK_EMPTY = 0x6000000000000000ULL;
constexpr Bitboard WQ_EMPTY = 0x0E00000000000000ULL;
constexpr Bitboard BK_EMPTY = 0x0000000000000060ULL;
constexpr Bitboard BQ_EMPTY = 0x000000000000000EULL;

constexpr Bitboard FILES[8] = {
    0x0101010101010101ULL,
    FILE_A << 1,
    FILE_A << 2,
    FILE_A << 3,
    FILE_A << 4,
    FILE_A << 5,
    FILE_A << 6,
    FILE_A << 7
};

constexpr Bitboard ROWS[8] = {
    0xFF00000000000000ULL,
    0x00FF000000000000ULL,
    0x0000FF0000000000ULL,
    0x000000FF00000000ULL,
    0x00000000FF000000ULL,
    0x0000000000FF0000ULL,
    0x000000000000FF00ULL,
    0x00000000000000FFULL
};

struct Coords { int rank; int file; };

constexpr   Coords intToCoords(int x){
                Coords coords;
                coords.rank = 7 - (x / 8);
                coords.file = x % 8;
                return coords;
            }

constexpr   int coordsToInt(Coords c){
                return (7 - c.rank) * 8 + c.file;
            }

constexpr   int coordsToInt(int rank, int file){
                return (7 - rank) * 8 + file;
            }

constexpr bool validCoords(Coords coords){
                return coords.file < 8 && coords.file >= 0 && coords.rank < 8 && coords.rank >= 0;
            }

inline void printBB(Bitboard b) {
    for (int rank = 7; rank >= 0; rank--) {
        for (int file = 0; file < 8; file++)
            std::cout << (hasPiece(b, coordsToInt(rank, file)) ? "1 " : ". ");
        std::cout << '\n';
    }
    std::cout << '\n';
}

#pragma once
#include <string>
#include <vector>
#include "types.h"
#include "bitboard.h"


struct UndoInfo {
    int captured;      
    int castling;
    int epSquare;
    int halfmoveClock;
};

class Board { 

public:
    //void makeMove(Move m);
    //void unmakeMove(Move m);

    Bitboard occupied() const { return bitboards[WHITE] | bitboards[BLACK]; }

    Bitboard occupiedColor(int color) const { return bitboards[color];}

    Bitboard getPieceType (int type, int color) const {return bitboards[type] & bitboards[color]; }

    void setEnPassant(int pos){epSquare = pos;}

    int getEnPassant() const {return epSquare;}

    bool loadBoardFromFEN(const std::string& fen);
    void print() const;
    int sideToMove() const { return stm; }

private:
    uint64_t bitboards[8] = {};
    int castling = 0;
    int epSquare = -1;
    int halfmoveClock = 0;
    int fullmoveNumber = 1;
    int stm = WHITE;

    std::vector<UndoInfo> history;

    void putPiece(int type, int color, int pos){
        setBit(bitboards[type], pos);
        setBit(bitboards[color], pos);
    }

    void removePiece(int type, int color, int pos){
        clearBit(bitboards[type], pos);
        clearBit(bitboards[color], pos);
    }

    void movePiece(int type, int color, int from, int to){
        removePiece(type, color, from);
        putPiece(type, color, to);
    }
};
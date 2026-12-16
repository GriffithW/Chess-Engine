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

    bool operator==(const UndoInfo&) const = default;
};

 

class Board { 

public:
    void makeMove(Move m);
    void unmakeMove(Move m);

    std::string toFEN() const;

    char charAt(int sq) const;

    Bitboard getColorsAttacks(int color) const;

    Bitboard occupied() const { return bitboards[WHITE] | bitboards[BLACK]; }

    Bitboard occupiedColor(int color) const { return bitboards[color];}

    Bitboard getPieceType (int type, int color) const {return bitboards[type] & bitboards[color]; }

    bool isCheck(int color) const;

    void setEnPassant(int pos){epSquare = pos;}

    int getEnPassant() const {return epSquare;}

    bool loadBoardFromFEN(const std::string& fen);
    void print() const;
    int sideToMove() const { return stm; }

    int castlingRights() const {return castling;}
    int pieceAt(int pos){return pieceOn[pos];}

    bool operator==(const Board&) const = default;   // add inside the Board class

    
private:

    #ifndef NDEBUG
    Move debugMove{};
    const char* debugWhere = "";
    std::string debugFenBefore;
    #endif
    int pieceOn[64];
    uint64_t bitboards[8] = {};
    int castling = 15;
    int epSquare = -1;
    int halfmoveClock = 0;
    int fullmoveNumber = 1;
    int stm = WHITE;

    std::vector<UndoInfo> history;

    void putPiece(int type, int color, int pos){
        setBit(bitboards[type], pos);
        setBit(bitboards[color], pos);
        pieceOn[pos] = type;
    }

    void removePiece(int type, int color, int pos){
        #ifndef NDEBUG
        bool badArgs = pos < 0 || pos > 63 || type < PAWN || type > KING
                || (color != WHITE && color != BLACK);
        if (badArgs || !hasPiece(bitboards[type], pos) || !hasPiece(bitboards[color], pos)) {
        std::cout << "removePiece failed in " << debugWhere << "\n"
                  << "  type " << type << ", color " << color << ", sq " << pos << "\n"
                  << "  move " << moveToString(debugMove) << " flag " << debugMove.flag << "\n"
                  << "  FEN (mid-move) " << toFEN() << "\n";
        std::exit(1);
    }
#endif
        clearBit(bitboards[type], pos);
        clearBit(bitboards[color], pos);
        pieceOn[pos] = NO_PIECE;
    }

    void movePiece(int type, int color, int from, int to){
        removePiece(type, color, from);
        putPiece(type, color, to);
    }

    
};
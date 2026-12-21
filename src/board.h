#pragma once
#include <string>
#include <vector>
#include "types.h"
#include "bitboard.h"
#include <random>
#include "nnue.h"

struct UndoInfo {
    int captured;      
    int castling;
    int epSquare;
    int halfmoveClock;
    uint64_t hash;
    bool operator==(const UndoInfo&) const = default;
};

struct NullUndo {
    int epSquare;
    int halfmoveClock;
};

class Board { 

public:
    void makeMove(Move m);
    void unmakeMove(Move m);

    std::string toFEN() const;
    int see(Move m) const;
    char charAt(int sq) const;
    
    Bitboard getColorsAttacks(int color) const;

    Bitboard occupied() const { return bitboards[WHITE] | bitboards[BLACK]; }

    Bitboard occupiedColor(int color) const { return bitboards[color];}

    Bitboard getPieceType (int type, int color) const {return bitboards[type] & bitboards[color]; }

    bool hasNonPawnMaterial(int color) const {return occupiedColor(color) & ~(getPieceType(PAWN, color) 
                                                                          | getPieceType(KING, color));}
    bool isCheck(int color) const;

    void setEnPassant(int pos){epSquare = pos;}

    int getEnPassant() const {return epSquare;}

    bool loadBoardFromFEN(const std::string& fen);
    void print() const;
    int sideToMove() const { return stm; }

    int castlingRights() const {return castling;}
    int pieceAt(int pos)const {return pieceOn[pos];}

    bool operator==(const Board&) const = default;   // add inside the Board class

    uint64_t hashKey() const {return hash;}

    uint64_t computeHash();
    bool epCapturable(int sq, int by) const;
    bool isRepetition() const;
    bool isFiftyMoves() const {return halfmoveClock >= 100;}

    NullUndo makeNullMove();

    void unmakeNullMove(const NullUndo& undo);
    void zobristHashInit();

    Bitboard attackersTo(int sq, Bitboard occ) const;
    void refreshAccumulator();
    int nnueEval() const;
private:

    #ifndef NDEBUG
    Move debugMove{};
    const char* debugWhere = "";
    std::string debugFenBefore;
    #endif

    
    std::vector<nnue::Accumulator> accStack;
    bool updateNNUE = true;

    uint64_t hash = 0;
    int pieceOn[64];
    uint64_t bitboards[8] = {};
    int castling = 15;
    int epSquare = -1;
    int halfmoveClock = 0;
    int fullmoveNumber = 1;
    int stm = WHITE;
    std::vector<uint64_t> hashHistory;
    std::vector<UndoInfo> history;
    uint64_t PIECE_KEYS[2][6][64];

    uint64_t SIDE_KEY;

    uint64_t EP_KEYS[8];
    uint64_t CASTLE_KEYS[16];

    
    void putPiece(int type, int color, int pos){
        setBit(bitboards[type], pos);
        setBit(bitboards[color], pos);
        pieceOn[pos] = type;
        hash ^= PIECE_KEYS[color - WHITE][type][pos];
        if(updateNNUE) nnue::add(accStack.back(), color, type, pos);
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
        hash ^= PIECE_KEYS[color - WHITE][type][pos];
        clearBit(bitboards[type], pos);
        clearBit(bitboards[color], pos);
        pieceOn[pos] = NO_PIECE;
        if(updateNNUE) nnue::sub(accStack.back(), color, type, pos);
    }

    void movePiece(int type, int color, int from, int to){
        removePiece(type, color, from);
        putPiece(type, color, to);
    }

};
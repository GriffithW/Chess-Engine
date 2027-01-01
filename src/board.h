#pragma once
#include <string>
#include <vector>
#include "types.h"
#include "bitboard.h"
#include <random>
#include "nnue.h"
#include "zobrist.h"
#include <array>

struct UndoInfo {
    int captured;      
    int castling;
    int epSquare;
    int halfmoveClock;
    uint64_t hash;
    uint64_t pawnHash;
    std::array<uint64_t, 2> nonPawnHash;
    Bitboard checkers;
    bool operator==(const UndoInfo&) const = default;
};

struct NullUndo {
    int epSquare;
    int halfmoveClock;
    Bitboard checkers;
};

class Board { 

public:
    static constexpr int ACC_CAPACITY = 1024 + MAX_PLY;
    void makeMove(Move m);
    void unmakeMove(Move m);
    Board() : accStack(ACC_CAPACITY){};
    std::string toFEN() const;
    int see(Move m) const;
    char charAt(int sq) const;
    
    Bitboard getColorsAttacks(int color) const;
    Bitboard attackedBy(int color) const;
    Bitboard occupied() const { return bitboards[WHITE] | bitboards[BLACK]; }

    Bitboard occupiedColor(int color) const { return bitboards[color];}

    Bitboard getPieceType (int type, int color) const {return bitboards[type] & bitboards[color]; }

    bool hasNonPawnMaterial(int color) const {return occupiedColor(color) & ~(getPieceType(PAWN, color) 
                                                                          | getPieceType(KING, color));}
    bool isCheck(int color) const;
    bool inCheck() const;
    bool isLegal(Move m) const;

    void setEnPassant(int pos){epSquare = pos;}

    int getEnPassant() const {return epSquare;}

    bool loadBoardFromFEN(const std::string& fen);
    void print() const;
    int sideToMove() const { return stm; }

    int castlingRights() const {return castling;}
    int pieceAt(int pos)const {return pieceOn[pos];}

    bool operator==(const Board& o) const {
    return hash == o.hash && stm == o.stm && castling == o.castling && epSquare == o.epSquare
        && halfmoveClock == o.halfmoveClock && fullmoveNumber == o.fullmoveNumber
        && std::equal(pieceOn, pieceOn + 64, o.pieceOn)
        && std::equal(bitboards, bitboards + 8, o.bitboards);
}

    uint64_t hashKey() const {return hash;}
    uint64_t pawnKey() const {return pawnHash;}
    uint64_t nonPawnKey(int color) const { return nonPawnHash[color - WHITE]; }
    uint64_t computeHash();
    bool epCapturable(int sq, int by) const;
    bool isRepetition() const;
    bool isFiftyMoves() const {return halfmoveClock >= 100;}

    NullUndo makeNullMove();
    void copyFrom(const Board& b);
    void unmakeNullMove(const NullUndo& undo);
    nnue::FinnyTable& getFinnyTable(){return finny;}
    Bitboard attackersTo(int sq, Bitboard occ) const;
    void refreshAccumulator();
    int nnueEval();
    bool seeGE(Move m, int threshhold) const;
    bool isPsuedoLegal(Move m) const;
    int getHalfMoveClock() const {return halfmoveClock;}
    int getFullMoveNumber() const {return fullmoveNumber;}
    bool isMirrored(int color) const {return (FILES[4] | FILES[5] | FILES[6] | FILES[7]) & bitboards[color] & bitboards[KING]; }
private:

    #ifndef NDEBUG
    Move debugMove{};
    const char* debugWhere = "";
    std::string debugFenBefore;
    #endif

    nnue::FinnyTable finny;
    uint64_t pawnHash = 0;
    std::vector<nnue::AccEntry> accStack;
    int accTop = 0;
    bool updateNNUE = true;
    Bitboard checkers;
    std::array<uint64_t, 2> nonPawnHash{};
    uint64_t hash = 0;
    int pieceOn[64]{};
    uint64_t bitboards[8] = {};
    int castling = 15;
    int epSquare = -1;
    int halfmoveClock = 0;
    int fullmoveNumber = 1;
    int stm = WHITE;
    std::vector<uint64_t> hashHistory;
    std::vector<UndoInfo> history;

    void putPiece(int type, int color, int pos){
        setBit(bitboards[type], pos);
        setBit(bitboards[color], pos);
        pieceOn[pos] = type;
        hash ^= zobrist::PIECE_KEYS[color - WHITE][type][pos];
        if(type == PAWN) pawnHash ^= zobrist::PIECE_KEYS[color - WHITE][type][pos];
        else if(type != KING) nonPawnHash[color - WHITE] ^= zobrist::PIECE_KEYS[color - WHITE][type][pos];

        if(updateNNUE) accStack[accTop].delta.addPiece(color, type, pos);
    
    }

    void putPieceLoad(int type, int color, int pos){
        setBit(bitboards[type], pos);
        setBit(bitboards[color], pos);
        pieceOn[pos] = type;
        hash ^= zobrist::PIECE_KEYS[color - WHITE][type][pos];
        if(type == PAWN) pawnHash ^= zobrist::PIECE_KEYS[color - WHITE][type][pos];
        else if(type != KING) nonPawnHash[color - WHITE] ^= zobrist::PIECE_KEYS[color - WHITE][type][pos];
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
        hash ^= zobrist::PIECE_KEYS[color - WHITE][type][pos];
        clearBit(bitboards[type], pos);
        clearBit(bitboards[color], pos);
        pieceOn[pos] = NO_PIECE;
        if(type == PAWN) pawnHash ^= zobrist::PIECE_KEYS[color - WHITE][type][pos];
        else if(type != KING) nonPawnHash[color - WHITE] ^= zobrist::PIECE_KEYS[color - WHITE][type][pos];
        if(updateNNUE) accStack[accTop].delta.subPiece(color, type, pos);
        
    }

    void movePiece(int type, int color, int from, int to){
        removePiece(type, color, from);
        putPiece(type, color, to);
    }

};
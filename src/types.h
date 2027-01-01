#pragma once
#include <cstdint>
#include <atomic>
#include <chrono>

using Bitboard = std::uint64_t;

enum Bound : uint8_t {EXACT, LOWER, UPPER, NONE};

enum { PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING, WHITE, BLACK };

enum CastlingRights { WK_CASTLE = 1, WQ_CASTLE = 2, BK_CASTLE = 4, BQ_CASTLE = 8 };

enum Direction { NORTH, SOUTH, EAST, WEST, NORTHEAST, NORTHWEST, SOUTHEAST, SOUTHWEST };

enum MoveFlag{ QUIET = 0, CAPTURE = 1, DOUBLE_PUSH = 2, EN_PASSANT = 4, CASTLE = 8, PROMOTION = 16};

enum GenType { ALL_MOVES, CAPTURES_ONLY, NOISY, QUIETGEN };
constexpr int MAX_PLY = 128;
constexpr int NO_PIECE = -1;
constexpr int NO_EVAL = -1'000'000;
constexpr int NO_SCORE = 0;
constexpr int NO_DEPTH = -7;

struct Move {
    int from;
    int to;
    int flag;
    int promotion;
    bool operator==(const Move&) const = default;
};

struct TTProbe {
    bool hit = false;
    Move move {};
    int score = 0;
    int eval = NO_EVAL;
    int depth = 0;
    Bound bound = EXACT;
    bool pvNode = false;
};

struct TTEntry {
            uint64_t key;
            Move best;
            int score;
            int eval;
            int depth;
            Bound bound;
            bool pvNode;
        };
        


struct StackEntry {
        int piece = -1;
        int to = 0;
        int staticEval = NO_EVAL;
        int doubleExt = 0;
        Move excluded{};
        Move killers[2] {};
        bool nullMove = false;
        bool ttPv = false;
        Bitboard threatened = 0;
};
struct SearchLimits { int softMs = 0, hardMs = 0, depth = MAX_PLY; uint64_t softNodes = 0; uint64_t hardNodes = 0; bool silent = false;};
struct SearchResult { Move best{}; int score = 0; int depth = 0; uint64_t nodes = 0; Move ponder{};};


struct SearchInfo{
    Move bestMove{};
    Move pvTable[MAX_PLY][MAX_PLY];
    int pvLength[MAX_PLY];
    int rootScore = 0;
    uint64_t rootNodes[64][64];
    StackEntry stack[MAX_PLY + 4];
    bool canStop = false;
    int completedDepth = 0;
};


struct MoveList {
    Move moves[256];
    int count = 0;

    void addMove(Move move){moves[count++] = move;}

    Move popMove(){return moves[--count];}

    int getCount() const {return count;}

    Move& operator[](int i){return moves[i];}

    const Move& operator[](int i) const {return moves[i];}

    Move* begin() {return moves;}

    Move* end() {return moves + count;}

    const Move* begin() const {return moves;}

    const Move* end() const {return moves + count;}
};


#include "bitboard.h"
#include "movegen.h"
#include "board.h"
#include <chrono>
#include "evaluate.h"
#include "transpositiontable.h"
namespace search {
    constexpr int MAX_PLY = 128;
    struct SearchInfo{
        uint64_t nodes = 0;
        bool stopped = false;
        bool canStop = false;
        Move bestMove{};
        std::chrono::steady_clock::time_point start;
        int timeLimitMs = 0;
        Move killers[MAX_PLY][2]{};
        int history[2][64][64]{};
    };

    void checkTime(SearchInfo& info);

    int negamax(Board& board, int depth, int alpha, int beta, int ply, SearchInfo& info, TranspositionTable& table, bool allowNull = true);

    int quiescence(Board& board, int alpha, int beta, SearchInfo& info);

    Move search(Board& board, int timeLimitMs, int depth, TranspositionTable& table);
}
#include "fathom/tbprobe.h"
#include "board.h"
#include "tb.h"

namespace TB{
    inline uint64_t toA1(Bitboard b) { return __builtin_bswap64(b); }
    int probeWDL(const Board& b) {
        if(popcount(b.occupied()) > (int)TB_LARGEST) return -1;
        if(b.castlingRights() != 0 || b.getHalfMoveClock() != 0) return -1;

        unsigned ep = b.getEnPassant() == -1 ? 0 : unsigned(b.getEnPassant() ^ 56);

        unsigned r = tb_probe_wdl(
            toA1(b.occupiedColor(WHITE)), toA1(b.occupiedColor(BLACK)),
            toA1(b.getPieceType(KING, WHITE) | b.getPieceType(KING, BLACK)), toA1(b.getPieceType(QUEEN, WHITE)| b.getPieceType(QUEEN, BLACK)),
            toA1(b.getPieceType(ROOK, WHITE) | b.getPieceType(ROOK, BLACK)), toA1(b.getPieceType(BISHOP, WHITE) | b.getPieceType(BISHOP, BLACK)),
            toA1(b.getPieceType(KNIGHT, WHITE) | b.getPieceType(KNIGHT, BLACK)), toA1(b.getPieceType(PAWN, WHITE) | b.getPieceType(PAWN, BLACK)),
            0, 0, ep, b.sideToMove() == WHITE);

        if (r == TB_RESULT_FAILED) return -1;

        int stm;
        if (r == TB_WIN) stm = 2;
        else if (r == TB_LOSS) stm = 0;
        else stm = 1;

        return stm;
    }

    int probeResultWhite(const Board& b){
        int stm = probeWDL(b);
        if (stm == -1) return -1;
        return b.sideToMove() == WHITE ? stm : 2 - stm;
}
}
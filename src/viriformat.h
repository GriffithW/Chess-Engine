#pragma once
#include "bitboard.h"
#include <string>
#include <fstream>
#include "board.h"

constexpr int UNMOVED_ROOK = 6;
class ViriWriter {
    public:
        explicit ViriWriter(const std::string& path) : out(path, std::ios::binary | std::ios::app) {}
        void startGame(const Board& b);
        void addMove(const Board& b, Move m, int scoreWhite);
        void endGame(int result);
    private:
        std::ofstream out;
        std::vector<uint8_t> buf;
        void u8(uint8_t v) {buf.push_back(v); }
        void u16(uint16_t v) { u8(v & 0xFF); u8(v >> 8); }
        void u64(uint64_t v) { for(int i = 0; i < 8; i++) u8(uint8_t(v >> (8 * i))); }
        int convertA8A1(int sq) const {return sq ^ 56;};
        bool isCastle(const Board& b, int a8sq) const {
            int r = b.castlingRights();  bool black = hasPiece(b.occupiedColor(BLACK), a8sq);
            return (!black && a8sq == 56 && (r & WQ_CASTLE)) || (!black && a8sq == 63 && (r & WK_CASTLE))
                        || ( black && a8sq == 0  && (r & BQ_CASTLE)) || ( black && a8sq == 7  && (r & BK_CASTLE));
        }
};
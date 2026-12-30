#include "viriformat.h"
#include <algorithm>

void ViriWriter::startGame(const Board& b){
    
    buf.clear();
    Bitboard occ = 0;
    Bitboard bb = b.occupied();
    while(bb){
        int sq = getLSB(bb);
        clearBit(bb, sq);
        occ |= 1ULL << convertA8A1(sq);
    }
    u64(occ);

    uint8_t nibbles[16] = {};
    int i = 0;
    bb = occ;
    while(bb){
        uint8_t pieceBits = 0;
        int sq = getLSB(bb);
        clearBit(bb, sq);
        //a8 = 0 coords
        int a8sq = convertA8A1(sq);
        int piece = b.pieceAt(a8sq);
        
        if(piece == ROOK && isCastle(b, a8sq)){
            pieceBits |= 6;
        }
        else{
            pieceBits |= b.pieceAt(a8sq);
        }
        if(hasPiece(b.occupiedColor(BLACK), a8sq)){
            pieceBits |= 8;
        }
        if(i % 2 == 0)
            nibbles[i / 2] = pieceBits;
        else{
            nibbles[i / 2] |= pieceBits << 4;
        }
        i++;
    }
    for(auto n : nibbles){
        u8(n);
    }

    uint8_t stm_enpassant = b.sideToMove() == BLACK ? 1 << 7 : 0;
    stm_enpassant |= b.getEnPassant() != -1 ? convertA8A1(b.getEnPassant()) : 64; 
    u8(stm_enpassant);
    u8(std::min(b.getHalfMoveClock(), 255));
    u16(b.getFullMoveNumber());
    u16(0); //position score
    u8(1); //result palceholder
    u8(0); //unused
}

void ViriWriter::addMove(const Board& b, Move m, int scoreWhite){
    uint16_t bytes = convertA8A1(m.from);
    if(m.flag & PROMOTION){
        bytes |= (m.promotion - KNIGHT) << 12;
        bytes |= 3 << 14;
    }
    else if(m.flag & EN_PASSANT){
        bytes |= 1 << 14;
    }
    else if(m.flag & CASTLE){
        bytes |= 2 << 14;
        bytes |= convertA8A1(m.to + (m.to % 8 == 2 ? -2 : 1)) << 6;
    }

    if(!(m.flag & CASTLE)){
        bytes |= convertA8A1(m.to) << 6;
    }
    u16(bytes);
    u16(uint16_t(int16_t(std::clamp(scoreWhite, -32767, 32767))));
}

void ViriWriter::endGame(int result){
    buf[30] = uint8_t(result);
    u16(0); u16(0);
    out.write(reinterpret_cast<const char*>(buf.data()), buf.size());
    out.flush();
}
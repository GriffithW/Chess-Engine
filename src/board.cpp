#include "board.h"
#include <iostream> 
#include <sstream>
#include <cctype>
#include <string_view>
#include <optional>
#include <bit>
#include <algorithm>
#include <array>
#include "attacks.h"

constexpr std::string_view PIECES = "pnbrqk";

struct PieceInfo { int type; int color; };
namespace {
    constexpr std::array<int, 64> generateCastleMask(){
        std::array<int, 64> m{};
        for(int i = 0; i < 64; i++) m[i] = WK_CASTLE | WQ_CASTLE | BK_CASTLE | BQ_CASTLE;

        m[0] &= ~BQ_CASTLE;

        m[4] &= ~(BK_CASTLE | BQ_CASTLE);

        m[7] &= ~BK_CASTLE;

        m[56] &= ~WQ_CASTLE;

        m[60] &= ~(WK_CASTLE | WQ_CASTLE);

        m[63] &= ~WK_CASTLE;

        return m;
    }

   
}

constexpr auto CASTLE_MASK = generateCastleMask();

std::optional<PieceInfo> charToPiece(char c){
    unsigned char uc = static_cast<unsigned char>(c);
    auto pos = PIECES.find(static_cast<unsigned char>(tolower(uc)));
    if(pos == std::string_view::npos) return std::nullopt;
    return PieceInfo{ static_cast<int>(pos), std::isupper(uc) ? WHITE : BLACK};
}

char pieceToChar(int type, int color) {
    char c = PIECES[type];
    return color == WHITE ? static_cast<char>(std::toupper(static_cast<unsigned char>(c))) : c;
}

bool Board::loadBoardFromFEN(const std::string& fen){
    std::istringstream ss(fen);
    std::string positions, sidesTurn, castleRights, ep;
    std::fill(std::begin(pieceOn), std::end(pieceOn), -1);
    
    for(auto& n : bitboards)
        n = 0;

    ss >> positions >> sidesTurn >> castleRights >> ep;
    if(!(ss >> halfmoveClock)) halfmoveClock = 0;
    if(!(ss >> fullmoveNumber)) fullmoveNumber = 1;

    int rank = 7, file = 0;

    for(char c : positions){
        if(c == '/'){ 
            rank--;
            file = 0;
        }
        else if(c >= '1' && c <= '8') {
            file += c - '0';
        }
        else{
            auto info = charToPiece(c);

            if(!info) return false;

            int pos = (7 - rank) * 8 + file;
            putPiece(info->type, info->color, pos);
            file++;
        }
    }

    castling = 0;

    for(char c : castleRights){
        if(c == 'K') castling |= WK_CASTLE;
        else if(c == 'Q') castling |= WQ_CASTLE;
        else if(c == 'k') castling |= BK_CASTLE;
        else if(c == 'q') castling |= BQ_CASTLE;
    }

    epSquare = (ep == "-" || ep.size() != 2) ? -1 : ('8' - ep[1]) * 8 + (ep[0] - 'a');

    stm = sidesTurn == "w" ? WHITE : BLACK;

    return true;
}

//doesn't count opposing king as blocker
Bitboard Board::getColorsAttacks(int color) const{
    Bitboard attacks = 0;
    
    Bitboard pawns = getPieceType(PAWN, color);

    attacks |= color != WHITE ? (pawns << 9) & ~FILE_A | (pawns << 7) & ~FILE_H : (pawns >> 7) & ~FILE_A | (pawns >> 9) & ~FILE_H;
    
    Bitboard knights = getPieceType(KNIGHT, color);

    while(knights){
        int k = getLSB(knights);
        clearBit(knights, k);
        attacks |= attacks::knight(k);
    }
    Bitboard k = getPieceType(KING, color);

    if(k)
        attacks |= attacks::king(getLSB(k));

    Bitboard o = occupied();
    
    Bitboard otherKing = getPieceType(KING, color == WHITE ? BLACK : WHITE);

    o ^= otherKing;

    Bitboard q = getPieceType(QUEEN, color);
    Bitboard diag = getPieceType(BISHOP, color) | q;
    Bitboard straight = getPieceType(ROOK, color) | q;
    // printBB(q);
    // printBB(diag);
    // printBB(straight);

    while(diag){
        int d = getLSB(diag);
        clearBit(diag, d);
        attacks |= attacks::bishop(o, d);
    }

    while(straight){
        int s = getLSB(straight);
        clearBit(straight, s);
        attacks |= attacks::rook(o, s);
    }
    return attacks;
}
bool Board::isCheck(int color) const {
    Bitboard attacks = getColorsAttacks(color == WHITE ? BLACK : WHITE);
     
    //printBB(attacks);
    return attacks & getPieceType(KING, color);
}

void Board::makeMove(Move move){
    #ifndef NDEBUG
    debugMove = move;
    debugWhere = "makeMove";
    #endif
    int us = stm;
    int them = us == WHITE ? BLACK : WHITE;
    
    int piece = pieceAt(move.from);
    
    UndoInfo info = {-1, castling, epSquare, halfmoveClock};
    
    halfmoveClock = (piece == PAWN) | (move.flag & CAPTURE) ? 0 : halfmoveClock + 1;

    
    epSquare = -1;
    castling &= CASTLE_MASK[move.from] & CASTLE_MASK[move.to];

    

    removePiece(piece, stm, move.from);

    if(move.flag & DOUBLE_PUSH){
        epSquare = stm == WHITE ? move.from - 8 : move.from + 8; 
    }
    else if(move.flag & EN_PASSANT){
        int sq = stm == WHITE ? move.to + 8 : move.to - 8;
        removePiece(PAWN, them, sq);
        info.captured = PAWN;
    }else if(move.flag & CASTLE){
        int r = move.to % 8 == 2 ? move.to + 1 : move.to - 1;
        int rfrom = move.to % 8 == 2 ? move.to - 2 : move.to + 1;
        movePiece(ROOK, stm, rfrom, r);
    }
    else if(move.flag & CAPTURE){
        info.captured = pieceAt(move.to);
        removePiece(pieceAt(move.to), them, move.to);
    }

    putPiece((move.flag & PROMOTION) ? move.promotion : piece, stm, move.to);
    
    history.push_back(info);

    fullmoveNumber = stm == BLACK ? fullmoveNumber + 1 : fullmoveNumber;
    stm = them;
}

void Board::unmakeMove(Move move){
    #ifndef NDEBUG
    debugMove = move;
    debugWhere = "unmakeMove";
    #endif
    int us = stm;
    int them = us == WHITE ? BLACK : WHITE;
    stm = them;
    them = us;

    int piece = pieceAt(move.to); 

    UndoInfo info = history.back();
    history.pop_back();

    halfmoveClock = info.halfmoveClock;
    castling = info.castling;
    epSquare = info.epSquare;

    removePiece(piece, stm, move.to);

    
    if(move.flag & EN_PASSANT){
        int sq = stm == WHITE ? move.to + 8 : move.to - 8;
        putPiece(PAWN, them, sq);
    }else if(move.flag & CASTLE){
        int r = move.to % 8 == 2 ? move.to + 1 : move.to - 1;
        int rfrom = move.to % 8 == 2 ? move.to - 2 : move.to + 1;
        movePiece(ROOK, stm, r, rfrom);
    }
    else if(move.flag & CAPTURE){
        putPiece(info.captured, them, move.to);
    }
    if(pieceAt(63) == 259)
        stm = stm;
    putPiece((move.flag & PROMOTION) ? PAWN : piece, stm, move.from);
    
    fullmoveNumber = stm == BLACK ? fullmoveNumber - 1 : fullmoveNumber;
}


void Board::print() const{
    std::vector<std::string> board(8, std::string(8, ' '));

    for(int i = 0; i < 6; ++i){
        uint64_t piecePositions = bitboards[i];

        while(piecePositions){
            uint64_t b = (piecePositions & -piecePositions);
            
            piecePositions -= b;

            int pos = std::countr_zero(b);

            auto coords = intToCoords(pos);

            board[coords.rank][coords.file] = bitboards[WHITE] & b ? toupper(PIECES[i]) : PIECES[i];

        }
    }

    for(int i = 7; i  >= 0; --i){
        std::cout << i + 1 << " | " << board[i] << '\n';
    }
    std::cout << "    ABCDEFGH\n";

}


char Board::charAt(int sq) const {
    Bitboard bit = intToBitPos(sq);
    for (int type = PAWN; type <= KING; type++)
        if (bitboards[type] & bit)
            return pieceToChar(type, (bitboards[WHITE] & bit) ? WHITE : BLACK);
    return '.';
}

std::string Board::toFEN() const {
    std::string fen;

    // 1. Piece placement: a8 = 0, so square order matches FEN order
    for (int row = 0; row < 8; row++) {
        int empty = 0;
        for (int file = 0; file < 8; file++) {
            char c = charAt(row * 8 + file);   // '.' for an empty square
            if (c == '.') {
                empty++;
                continue;
            }
            if (empty) { fen += char('0' + empty); empty = 0; }
            fen += c;
        }
        if (empty) fen += char('0' + empty);
        if (row < 7) fen += '/';
    }

    // 2. Side to move
    fen += (sideToMove() == WHITE) ? " w " : " b ";

    // 3. Castling rights
    std::string castle;
    if (castling & WK_CASTLE) castle += 'K';
    if (castling & WQ_CASTLE) castle += 'Q';
    if (castling & BK_CASTLE) castle += 'k';
    if (castling & BQ_CASTLE) castle += 'q';
    fen += castle.empty() ? "-" : castle;

    // 4. En passant square
    fen += ' ';
    if (epSquare == -1) {
        fen += '-';
    } else {
        fen += char('a' + epSquare % 8);
        fen += char('0' + 8 - epSquare / 8);
    }

    // 5. Move clocks
    fen += ' ' + std::to_string(halfmoveClock) + ' ' + std::to_string(fullmoveNumber);
    return fen;
}
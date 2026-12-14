#include "board.h"
#include <iostream> 
#include <sstream>
#include <cctype>
#include <string_view>
#include <optional>
#include <bit>


constexpr std::string_view PIECES = "pnbrqk";

struct PieceInfo { int type; int color; };

struct Coords { int rank; int file; };

std::optional<PieceInfo> charToPiece(char c){
    unsigned char uc = static_cast<unsigned char>(c);
    auto pos = PIECES.find(static_cast<unsigned char>(tolower(uc)));
    if(pos == std::string_view::npos) return std::nullopt;
    return PieceInfo{ static_cast<int>(pos), std::isupper(uc) ? WHITE : BLACK};
}

Coords intToCoords(int x){
    return {x / 8, x % 8};
}

bool Board::loadBoardFromFEN(const std::string& fen){
    std::istringstream ss(fen);
    std::string positions, sidesTurn, castleRights, ep;
    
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

            int pos = rank * 8 + file;
            uint64_t b = 1ULL << pos;
            bitboards[info->type] |= b;
            bitboards[info->color] |= b;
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

    epSquare = (ep == "-" || ep.size() != 2) ? -1 : (ep[1] - '1') * 8 + (ep[0] - 'a');

    stm = sidesTurn == "w" ? WHITE : BLACK;

    return true;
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

    for(int i = 7; i >= 0; --i){
        std::cout << i + 1 << " | " << board[i] << '\n';
    }
    std::cout << "    ABCDEFGH\n";

}
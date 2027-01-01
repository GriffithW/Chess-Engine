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
#include <random>
#include "evaluate.h"
#include "movegen.h"
#include <cstring>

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

Bitboard Board::attackersTo(int sq, Bitboard occ) const {
    Bitboard knights = bitboards[KNIGHT];
    Bitboard kings = bitboards[KING];
    Bitboard diags = bitboards[BISHOP] | bitboards[QUEEN];
    Bitboard orthos = bitboards[ROOK] | bitboards[QUEEN];
    
    return attacks::pawn(sq, BLACK) & getPieceType(PAWN, WHITE) |
           attacks::pawn(sq, WHITE) & getPieceType(PAWN, BLACK) |
           attacks::knight(sq)      & knights                   |
           attacks::king(sq)        & kings                     |
           attacks::bishop(occ, sq) & diags              |
           attacks::rook(occ, sq) & orthos;
}

Bitboard Board::attackedBy(int color) const {
    Bitboard res = 0;
    Bitboard occ = occupied();
    
    Bitboard diag = getPieceType(BISHOP, color) || getPieceType(QUEEN, color); 
    while(diag){
        int sq = getLSB(diag);
        clearBit(diag, sq);
        res |= attacks::bishop(occ, sq);
    }

    Bitboard ortho = getPieceType(ROOK, color) || getPieceType(QUEEN, color); 
    while(ortho){
        int sq = getLSB(ortho);
        clearBit(ortho, sq);
        res |= attacks::rook(occ, sq);
    }

    Bitboard pawns = getPieceType(PAWN, color);
    while(pawns){
        int sq = getLSB(pawns);
        clearBit(pawns, sq);
        res |= attacks::pawn(sq, color);
    }
    Bitboard knights = getPieceType(KNIGHT, color);
    while(knights){
        int sq = getLSB(knights);
        clearBit(knights, sq);
        res |= attacks::knight(sq);
    }
    Bitboard king = getPieceType(king, color);
    res |= attacks::king(getLSB(king));
    return res;
}
constexpr int SEE_VALUE[6] = { 100, 300, 300, 500, 900, 20000 };

int Board::see(Move m) const {
    int from = m.from, to = m.to;

    int captured = (m.flag & EN_PASSANT) ? PAWN
                 : (m.flag & CAPTURE) ? pieceAt(to)
                 : -1;

    int gain[32];
    int d = 0;
    gain[0] = (captured >= 0) ? SEE_VALUE[captured] : 0;
    int them = (sideToMove() == WHITE) ? BLACK : WHITE;

    Bitboard occ = intToBitPos(from) ^ occupied();
    if (m.flag & EN_PASSANT)
        occ ^= intToBitPos(to + (sideToMove() == WHITE ? 8 : -8));

    Bitboard attTo = attackersTo(to, occ);
    if(!(m.flag & CAPTURE)){
        if(!(attTo & occupiedColor(them)))
            return 0;
    }

    int attackerType = pieceAt(from);
    int side = (sideToMove() == WHITE) ? BLACK : WHITE;

    Bitboard diag = bitboards[BISHOP] | bitboards[QUEEN];
    Bitboard ortho = bitboards[ROOK] | bitboards[QUEEN];
    Bitboard attackers = attTo & occ;

    while(true) {
        Bitboard ours = attackers & bitboards[side];
        if(!ours) break;

        int type = PAWN;
        Bitboard pick = 0;
        for(; type <= KING; type++){
            pick = ours & bitboards[type];
            if(pick) break;
        }

        if (type == KING && (attackers & bitboards[side == WHITE ? BLACK : WHITE] & occ))
            break;

        d++;
        gain[d] = SEE_VALUE[attackerType] - gain[d - 1];
        if(std::max(-gain[d - 1], gain[d]) < 0) break;

        //removes piece from occupied and finds if new pieces now attack
        occ ^= pick & -pick;
        attackers |= (attacks::bishop(occ, to) & diag)
                    | (attacks::rook(occ, to) & ortho);
        attackers &= occ;

        attackerType = type;
        side = (side == WHITE) ? BLACK : WHITE;
    }

    while(d > 0){
        gain[d - 1] = -std::max(-gain[d - 1], gain[d]);
        d--;
    }
    return gain[0];
}

bool Board::seeGE(Move m, int threshhold) const {
    int from = m.from, to = m.to;
    int victim = (m.flag & EN_PASSANT) ? PAWN : (m.flag & CAPTURE) ? pieceAt(to) : -1;

    int swap = (victim >= 0 ? SEE_VALUE[victim] : 0) - threshhold;
    if (swap < 0) return false;

    swap = SEE_VALUE[pieceAt(from)] - swap;
    if(swap <= 0) return true;


    Bitboard occ = occupied() ^ intToBitPos(from) ^ intToBitPos(to);
    if(m.flag & EN_PASSANT) 
        occ ^= intToBitPos(to + (sideToMove() == WHITE ? 8 : -8));

    Bitboard diag = bitboards[BISHOP] | bitboards[QUEEN];
    Bitboard ortho = bitboards[ROOK] | bitboards[QUEEN];
    Bitboard attackers = attackersTo(to, occ);
    int res = 1;
    int sideTM = sideToMove();

    while(true){
        sideTM = (sideTM == WHITE) ? BLACK : WHITE;
        attackers &= occ;
        Bitboard ours = attackers & occupiedColor(sideTM);
        if(!ours) break;
        res ^= 1;

        int type = PAWN;
        Bitboard pick = 0;
        for(; type <= KING; type++) 
            if((pick = ours & bitboards[type])) break;

        if (type == KING)
            return (attackers & occupiedColor(sideTM == WHITE ? BLACK : WHITE)) ? res ^ 1 : res;

        swap = SEE_VALUE[type] - swap;
        if (swap < res) break;

        occ ^= pick & -pick;
        attackers |= (attacks::bishop(occ, to) & diag) | (attacks::rook(occ, to) & ortho);
    }
    return res;
}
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

bool Board::isRepetition() const {
    int size = static_cast<int>(hashHistory.size());
    int limit = std::min(halfmoveClock, size);
    for(int back = 4; back <= limit; back += 2)
        if(hashHistory[size - back] == hash) return true;
    return false;
}

void Board::refreshAccumulator(){
    accTop = 0;
    finny.reset();
    nnue::refreshFromFinny(*this, finny, accStack[0].acc, WHITE);
    nnue::refreshFromFinny(*this, finny, accStack[0].acc, BLACK);
    accStack[0].computed[0] = true;
    accStack[0].computed[1] = true;
}
bool Board::loadBoardFromFEN(const std::string& fen){
    accTop = 0;
    hashHistory.clear();
    history.clear();
    std::istringstream ss(fen);
    std::string positions, sidesTurn, castleRights, ep;
    std::fill(std::begin(pieceOn), std::end(pieceOn), -1);
    hash = 0;
    pawnHash = 0;
    nonPawnHash = {};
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
            putPieceLoad(info->type, info->color, pos);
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
    hash ^= zobrist::CASTLE_KEYS[castling];

    epSquare = (ep == "-" || ep.size() != 2) ? -1 : ('8' - ep[1]) * 8 + (ep[0] - 'a');

    if(epSquare != -1)
        hash ^= zobrist::EP_KEYS[epSquare % 8];

    stm = sidesTurn == "w" ? WHITE : BLACK;
    checkers = attackersTo(getLSB(getPieceType(KING, stm)), occupied()) & bitboards[stm == WHITE ? BLACK : WHITE];
    if(stm == BLACK)
        hash ^= zobrist::SIDE_KEY;

    refreshAccumulator();
    return true;
}
int Board::nnueEval() {
    if(evaluate::insufficientMaterial(*this)) return 0;
    return std::clamp(nnue::evaluate(accStack.data(), accTop,  *this, finny), -TB_WIN_SCORE + 1, TB_WIN_SCORE - 1);
}

bool Board::isPsuedoLegal(Move m) const {
    int us = sideToMove();
    int them = us == WHITE ? BLACK : WHITE;
    int piece = pieceAt(m.from);
    if(m.from == m.to || !hasPiece(bitboards[us], m.from)){
        return false;
    }
    if(m.flag & CASTLE){
        if(piece != KING) return false;
            MoveList castles;
            movegen::findCastles(*this, castles);
            for(int i = 0; i < castles.count; i++)
                if(castles.moves[i] == m) return true;
                    return false;
    }

    if(m.flag & EN_PASSANT){
        if(!(m.flag & CAPTURE) || piece != PAWN || m.to != epSquare 
            || !hasPiece(getPieceType(PAWN, them), m.to + (us == WHITE ? 8 : -8)))
            return false;
    }
    else if(m.flag & CAPTURE){
        if(!hasPiece(bitboards[them], m.to))
            return false;
    }
    else{
        if(hasPiece(occupied(), m.to))
            return false;
    }

    if(pieceAt(m.from) != PAWN){
        if(m.flag & (PROMOTION | DOUBLE_PUSH | EN_PASSANT)) return false;
        return hasPiece(attacks::getAttackType(piece, m.to, occupied()), m.from);
    }

    int fwd = us == WHITE ? -8 : 8;
    bool toLastRank = hasPiece(us == WHITE ? ROWS[7] : ROWS[0], m.to);
    if(toLastRank != bool(m.flag & PROMOTION)) return false;
    if((m.flag & PROMOTION) && (m.promotion < KNIGHT || m.promotion > QUEEN)) return false;

    if(m.flag & CAPTURE)
        return hasPiece(attacks::pawn(m.from, us), m.to);

    if(m.flag & DOUBLE_PUSH)
        return hasPiece(us == WHITE ? ROWS[1] : ROWS[6], m.from)
            && m.to == m.from + 2 * fwd
            && !hasPiece(occupied(), m.from + fwd);

    return m.to == m.from + fwd;
}
bool Board::isLegal(Move m) const {
    
        int piece = pieceAt(m.from);
        int us = sideToMove();
        int them = us == WHITE ? BLACK : WHITE;
        Bitboard enemies = bitboards[them];
        Bitboard occ = occupied() ^ intToBitPos(m.from);
        if(piece == KING){
            return !(attackersTo(m.to, occ) & enemies);                    
        }
        else{          
            Bitboard captured = 0;
            if(m.flag & EN_PASSANT)
                captured = intToBitPos(m.to + (us == WHITE ? 8 : -8));
            else if(m.flag & CAPTURE)
                captured = intToBitPos(m.to);

            occ = (occ & ~captured) | intToBitPos(m.to);
            if(attackersTo(getLSB(getPieceType(KING, us)), occ) & enemies & ~captured)
                return false;  
        }
        return true;
}


NullUndo Board::makeNullMove(){
    checkers = 0;
    NullUndo undo{ epSquare, halfmoveClock, checkers };
    hashHistory.push_back(hash);
    stm = stm == WHITE ? BLACK : WHITE; hash ^= zobrist::SIDE_KEY; 
    if(epSquare != -1){ hash ^= zobrist::EP_KEYS[epSquare % 8]; epSquare = -1; }
    halfmoveClock = 0;
    return undo; 
}

void Board::unmakeNullMove(const NullUndo& undo){
    stm = (stm == WHITE) ? BLACK : WHITE;
    epSquare = undo.epSquare;
    halfmoveClock = undo.halfmoveClock;
    checkers = undo.checkers;
    hash = hashHistory.back();
    hashHistory.pop_back();
}

uint64_t Board::computeHash(){
    Bitboard o = occupiedColor(BLACK);
    uint64_t h = 0;
    while(o){
        int p = getLSB(o);
        clearBit(o, p);
        h ^= zobrist::PIECE_KEYS[1][pieceAt(p)][p];
    }
    o = occupiedColor(WHITE);
    while(o){
        int p = getLSB(o);
        clearBit(o, p);
        h ^= zobrist::PIECE_KEYS[0][pieceAt(p)][p];
    }
    if(epSquare != -1)
        h ^= zobrist::EP_KEYS[epSquare % 8];

    h ^= zobrist::CASTLE_KEYS[castling];

    if(stm == BLACK)
        h ^= zobrist::SIDE_KEY; 

    return h;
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
    int them = color == WHITE ? BLACK : WHITE;
    int ksq = getLSB(getPieceType(KING, color));
    return attackersTo(ksq, occupied()) & occupiedColor(them);
}
bool Board::inCheck() const {return checkers != 0;}
bool Board::epCapturable(int sq, int by) const {
    int pushed = by == BLACK ? sq - 8 : sq + 8;      // where the double-pushed pawn landed
    Bitboard p = 1ULL << pushed;
    Bitboard beside = ((p << 1) & ~FILE_A) | ((p >> 1) & ~FILE_H);
    return beside & getPieceType(PAWN, by);
}
void Board::copyFrom(const Board& b){
    finny = b.finny;
    pawnHash = b.pawnHash;
    nonPawnHash = b.nonPawnHash;
    accStack[0] = b.accStack[b.accTop];
    accTop = 0;
    updateNNUE = b.updateNNUE;
    hash = b.hash;
    checkers = b.checkers;
    std::memcpy(pieceOn, b.pieceOn, sizeof(pieceOn));
    std::memcpy(bitboards, b.bitboards, sizeof(bitboards));
    castling = b.castling;
    epSquare = b.epSquare;
    halfmoveClock = b.halfmoveClock;
    fullmoveNumber = b.fullmoveNumber;
    stm = b.stm;
    hashHistory = b.hashHistory;
    history = b.history;
    for(int c : {WHITE, BLACK}){
        int pi = pIdx(c);
        if(!accStack[0].computed[pi]) nnue::refreshFromFinny(*this, finny, accStack[0].acc, c);
        accStack[0].computed[pi] = true;
        accStack[0].needsRefresh[pi] = false;
    }
}
void Board::makeMove(Move move){

    accTop++;
    accStack[accTop].delta.clear();
    accStack[accTop].computed[0] = accStack[accTop].computed[1] = false;
    accStack[accTop].needsRefresh[0] = accStack[accTop].needsRefresh[1] = false;
    int us = stm;
    int them = us == WHITE ? BLACK : WHITE;
    int bucketBefore = nnue::bucketOf(*this, stm);
    bool mirroredBefore = nnue::mirrorOf(*this, stm);
    hashHistory.push_back(hash);
    int piece = pieceAt(move.from);
    UndoInfo info = {-1, castling, epSquare, halfmoveClock, hash, pawnHash, nonPawnHash, checkers};

    if(epSquare != -1) hash ^= zobrist::EP_KEYS[epSquare % 8];

    
    halfmoveClock = (piece == PAWN) | (move.flag & CAPTURE) ? 0 : halfmoveClock + 1;

    hash ^= zobrist::CASTLE_KEYS[castling];
    epSquare = -1;
    castling &= CASTLE_MASK[move.from] & CASTLE_MASK[move.to];
    hash ^= zobrist::CASTLE_KEYS[castling];

    

    removePiece(piece, stm, move.from);

    if(move.flag & DOUBLE_PUSH){
        int sq = stm == WHITE ? move.from - 8 : move.from + 8;
        if(epCapturable(sq, them)){
            epSquare = sq;
            hash ^= zobrist::EP_KEYS[epSquare % 8];
        }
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
    hash ^= zobrist::SIDE_KEY;
    stm = them;
    checkers = attackersTo(getLSB(getPieceType(KING, them)), occupied()) & bitboards[us];

    if(piece == KING && (nnue::bucketOf(*this, us) != bucketBefore || nnue::mirrorOf(*this, us) != mirroredBefore)){
        accStack[accTop].needsRefresh[pIdx(us)] = true;
    }
    
}

void Board::unmakeMove(Move move){
    #ifndef NDEBUG
    debugMove = move;
    debugWhere = "unmakeMove";
    #endif
    accTop--;
    updateNNUE = false;
    int us = stm;
    int them = us == WHITE ? BLACK : WHITE;
    stm = them;
    them = us;

    int piece = pieceAt(move.to); 

    UndoInfo info = history.back();
    history.pop_back();
    hashHistory.pop_back();
    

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
    putPiece((move.flag & PROMOTION) ? PAWN : piece, stm, move.from);
    
    fullmoveNumber = stm == BLACK ? fullmoveNumber - 1 : fullmoveNumber;

    halfmoveClock = info.halfmoveClock;
    castling = info.castling;
    epSquare = info.epSquare;
    hash = info.hash;
    pawnHash = info.pawnHash;
    nonPawnHash = info.nonPawnHash;
    updateNNUE = true;
    checkers = info.checkers;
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
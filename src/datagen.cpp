#include "datagen.h"
#include <random>
#include <numeric>
#include <algorithm>
#include <ranges>
#include "evaluate.h"
#include "transpositiontable.h"
#include <fstream>
#include "viriformat.h"
#include "fathom/tbprobe.h"

const std::string START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

inline uint64_t toA1(Bitboard b) { return __builtin_bswap64(b); }
namespace {
    int probeResultWhite(const Board& b) {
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

        return b.sideToMove() == WHITE ? stm : 2 - stm;
    }
}
bool Datagen::playRandomMove(){
    MoveList moves;
    movegen::generateMoves(board, moves);
    std::vector<int> nums(moves.count);
    std::iota(nums.begin(), nums.end(), 0);
    std::shuffle(nums.begin(), nums.end(), gen);

    for(int x : nums){
        board.makeMove(moves[x]);
        if(board.isCheck(board.sideToMove() == WHITE ? BLACK : WHITE)){
            board.unmakeMove(moves[x]);
        }
        else{
            return true;
        }
    }

    return false;
}

bool hasLegalMove(Board& board) {
    MoveList moves;
    movegen::generateMoves(board, moves);
    int us = board.sideToMove();
    for (int i = 0; i < moves.count; i++) {
        board.makeMove(moves[i]);
        bool legal = !board.isCheck(us);
        board.unmakeMove(moves[i]);
        if (legal) return true;
    }
    return false;
}
void Datagen::genData(int n, const std::string& path, uint64_t seed){
    gen.seed(seed);
    TranspositionTable tt;
    tt.resize(32); 
    auto searcher = std::make_unique<Searcher>(&tt, board);
    for(int i = 0; i < n; i++){
        board.loadBoardFromFEN(START_FEN);
        searcher->clearHist();
        tt.resize(32); 
        
        bool noMove = false;
        int randomPlies = 8 + (gen() % 2);
        for(auto _ : std::views::iota(0, randomPlies)){
            if(!playRandomMove()) {noMove = true; break;}
        }
        if(noMove) continue;

        int openEval = 0;
        SearchResult res = searcher->searchImpl<true>(board, {0, 0, 10, 5000});
        openEval = res.score;
        if(std::abs(openEval) > 200) continue;

        int result = 1;
        int winPlies = 0, drawPlies = 0;
        ViriWriter writer(path);
        writer.startGame(board);

        for(int ply = 0; ply < 400; ply++){
            
            
            if(!hasLegalMove(board)){
                result = board.isCheck(board.sideToMove())
                ? (board.sideToMove() == WHITE ? 0 : 2)   
                : 1;                                         
                break;
            }
            int evalOut = 0;
            res = searcher->searchImpl<true>(board, {0, 0, 60, 10000});
            Move m = res.best;
            evalOut = res.score;

            int whiteEval = board.sideToMove() == WHITE ? evalOut : -evalOut;

            if(m == Move{}) break;

            winPlies = std::abs(whiteEval) >= 1000 ? winPlies + 1 : 0;
            drawPlies = std::abs(whiteEval) <= 10 ? drawPlies + 1 : 0;
            if(winPlies >= 6) { result = whiteEval > 0 ? 2 : 0; break;}
            if(ply >= 60 && drawPlies >= 8) { result = 1; break; }
            
            writer.addMove(board, m, whiteEval);
            
            board.makeMove(m);
            int tb = probeResultWhite(board);
            if(tb != -1) {result = tb; break;}
            if(board.isRepetition() || board.isFiftyMoves()){
                result = 1; break;
            }
        }
        
        writer.endGame(result);
        result = 1;
    }
}



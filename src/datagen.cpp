#include "datagen.h"
#include <random>
#include <numeric>
#include <algorithm>
#include <ranges>
#include "evaluate.h"
#include "transpositiontable.h"
#include <fstream>
#include "viriformat.h"
#include "tb.h"
#include <cstring>

const std::string START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";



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
    SharedState shared;
    shared.table.resize(4);
    shared.nodes = std::vector<NodeCounter>(1);
    auto searcher = std::make_unique<Searcher>(0, shared);
    bool skip = false;
    SearchLimits openLim; openLim.depth = 10; openLim.softNodes = 5000;  openLim.hardNodes = 25000;  openLim.silent = true;
    SearchLimits moveLim; moveLim.depth = 60; moveLim.softNodes = 10000; moveLim.hardNodes = 50000; moveLim.silent = true;
    for(int i = 0; i < n; i++){

        board.loadBoardFromFEN(START_FEN);
        searcher->clearHist();
        shared.table.clear(); 

        bool noMove = false;
        int randomPlies = 8 + (gen() % 2);
        for(auto _ : std::views::iota(0, randomPlies)){
            if(!playRandomMove()) {noMove = true; break;}
        }
        if(noMove) continue;

        int openEval = 0;
        shared.table.newSearch();
        SearchResult res = searcher->search(board, openLim);
        openEval = res.score;
        if(std::abs(openEval) > 300) continue;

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
            shared.table.newSearch();
            res = searcher->search(board, moveLim);
            Move m = res.best;
            evalOut = res.score;

            int whiteEval = board.sideToMove() == WHITE ? evalOut : -evalOut;

            if(m == Move{}) {
                skip = true;
                break;
            }

            winPlies = std::abs(whiteEval) >= 1000 ? winPlies + 1 : 0;
            drawPlies = std::abs(whiteEval) <= 10 ? drawPlies + 1 : 0;
            if(winPlies >= 6) { result = whiteEval > 0 ? 2 : 0; break;}
            if(ply >= 60 && drawPlies >= 8) { result = 1; break; }
            
            writer.addMove(board, m, whiteEval);
            
            board.makeMove(m);
            int tb = TB::probeResultWhite(board);
            if(tb != -1) {result = tb; break;}
            if(board.isRepetition() || board.isFiftyMoves()){
                result = 1; break;
            }
        }
        
        
        if(!skip){
            writer.endGame(result);
        }
        skip = false;
        result = 1;
    }
}



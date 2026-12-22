#include "datagen.h"
#include <random>
#include <numeric>
#include <algorithm>
#include <ranges>
#include "evaluate.h"
#include "transpositiontable.h"
#include <fstream>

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
    std::vector<std::string> positionsData;
    gen.seed(seed);
    std::ofstream out(path, std::ios::app);
    if(!out){ std::cerr << "cannot open " << path << '\n'; return; }
    for(int i = 0; i < n; i++){
        board.loadBoardFromFEN(START_FEN);
        TranspositionTable tt;
        tt.resize(32); search::clearHistory();
        bool noMove = false;
        int randomPlies = 8 + (gen() % 2);
        for(auto _ : std::views::iota(0, randomPlies)){
            if(!playRandomMove()) {noMove = true; break;}
        }
        if(noMove) continue;
        int openEval = 0;
        search::searchImpl<true>(board, 0, 0, 10, tt, nullptr, 5000, &openEval);
        if(std::abs(openEval) > 200) continue;

        std::string result;
        int winPlies = 0, drawPlies = 0;
        for(int ply = 0; ply < 400; ply++){
            
            
            if(!hasLegalMove(board)){
                result = board.isCheck(board.sideToMove())
                ? (board.sideToMove() == WHITE ? "0.0" : "1.0")   
                : "0.5";                                         
                break;
            }
            int evalOut = 0;
            Move m = search::searchImpl<true>(board, 0, 0, 15, tt, nullptr, 10000, &evalOut);
            int whiteEval = board.sideToMove() == WHITE ? evalOut : -evalOut;
            if(m == Move{}) break;
            winPlies = std::abs(whiteEval) >= 1000 ? winPlies + 1 : 0;
            drawPlies = std::abs(whiteEval) <= 10 ? drawPlies + 1 : 0;
            if(winPlies >= 6) { result = whiteEval > 0 ? "1.0" : "0.0"; break;}

            if(ply >= 60 && drawPlies >= 8) { result = "0.5"; break; }
            
            if(!(m.flag & CAPTURE) && !(m.flag & PROMOTION) && !board.isCheck(board.sideToMove()) && std::abs(whiteEval) < 2000){
                positionsData.push_back(board.toFEN());
                positionsData.back() += " | " + std::to_string(whiteEval);
            }
            board.makeMove(m);

            if(board.isRepetition() || board.isFiftyMoves()){
                result = "0.5"; break;
            }
        }
        
        if(result.empty()) result = "0.5";

        for(auto& s : positionsData){
            s += " | " + result;
            out << s << '\n';
        }
        result = {};
        positionsData = {};
    }
}



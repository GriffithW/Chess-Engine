
#include "uci.h"
#include <random>

const std::string START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

namespace uci{
    namespace{
        bool parseMove(const Board& board, std::string s, Move& move){
            MoveList moves;
            movegen::generateMoves(board, moves);

            for(int i = 0; i < moves.count; ++i){
                if(moveToString(moves[i]) == s){
                    move = moves[i];
                    return true;
                }
            }
            return false;
        }
        void handlePosition(Board& board, std::istringstream& ss){
            std::string token;
            ss >> token;

            if(token == "startpos"){
                board.loadBoardFromFEN(START_FEN);
                ss >> token;
            }
            else if(token == "fen"){
                std::string fen, part;
                while(ss >> part && part != "moves"){
                    fen += part + " ";
                }
                board.loadBoardFromFEN(fen);
                token = part;
            }

            if(token == "moves"){
                std::string moveStr;

                while(ss >> moveStr){
                    Move m;
                    if(!parseMove(board, moveStr, m)) break;

                    board.makeMove(m);
                }
            }
        }

        void handleGo(Board& board, std::istringstream& ss){
            int wtime = 0, btime = 0, winc = 0, binc = 0, depth = 0, movetime = 0;
            std::string token;
            while(ss >> token){
                if(token == "wtime") ss >> wtime;
                else if(token == "btime") ss >> btime;
                else if(token == "winc") ss >> winc;
                else if(token == "binc") ss >> binc;
                else if(token == "depth") ss >> depth;
                else if(token == "movetime") ss >> movetime;
            }

            MoveList moves, legal;
            movegen::generateMoves(board, moves);

            for(int i = 0; i < moves.count; ++i){
                int mover = board.sideToMove();
                board.makeMove(moves.moves[i]);
                if(!board.isCheck(mover)) legal.addMove(moves.moves[i]);
                board.unmakeMove(moves.moves[i]);
            }

            static std::mt19937 rng(std::random_device{}());
            if(legal.count > 0){
                Move m = legal.moves[std::uniform_int_distribution<int>(0, legal.count - 1)(rng)];
                std::cout << "bestmove " << moveToString(m) << std::endl;
            }
            else{
                std::cout << "bestmove 0000" << std::endl;
            }
        }
    }

    void uciLoop(){
        Board board;
        board.loadBoardFromFEN(START_FEN);

        std::string line;

        while(std::getline(std::cin, line)){
            std::istringstream ss(line);
            std::string cmd;
            ss >> cmd; 

            if(cmd == "uci"){
                std::cout << "id name MyEngine\n"
                          << "id author Griffith\n"
                          << "uciok" << std::endl;
            }
            else if(cmd == "isready") std::cout << "readyok" <<std::endl;
            else if(cmd == "ucinewgame") board.loadBoardFromFEN(START_FEN);
            else if(cmd == "position") handlePosition(board, ss);
            else if(cmd == "go") handleGo(board, ss);
            else if(cmd == "quit") break;
        }
    }

}
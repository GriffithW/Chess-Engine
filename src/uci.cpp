
#include "uci.h"
#include <random>
#include <algorithm>
#include "datagen.h"
#include "history.h"
#include "fathom/tbprobe.h"
#include "thread_pool.h"

const std::string START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
namespace uci{
    namespace{
        SharedState shared;
        ThreadPool pool;
        int mb = 16;
        int moveOverhead = 100;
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
                    board.refreshAccumulator();
                }
            }
        }

        void handleGo(Board& board, std::istringstream& ss){
            int wtime = 0, btime = 0, winc = 0, binc = 0, depth = 0, movetime = 0, movestogo = 0;
            bool ponder = false;
            std::string token;
            while(ss >> token){
                if(token == "wtime") ss >> wtime;
                else if(token == "btime") ss >> btime;
                else if(token == "winc") ss >> winc;
                else if(token == "binc") ss >> binc;
                else if(token == "depth") ss >> depth;
                else if(token == "movetime") ss >> movetime;
                else if(token == "movestogo") ss >> movestogo;
                else if(token == "ponder") ponder = true;
            }

            int clock  = (board.sideToMove() == WHITE) ? wtime : btime;
            int myInc  = (board.sideToMove() == WHITE) ? winc : binc;
            int myTime = std::max(0, clock - moveOverhead);


            int mtg = movestogo > 0 ? movestogo : 22;
            int soft = 0;
            int hard = 0;                                  
            if(movetime){
                soft = std::max(1, movetime - moveOverhead) * 2;
                hard = std::max(1, movetime - moveOverhead);
            }else if(clock > 0){
                soft = std::max(1, std::min(myTime, myTime / mtg + myInc * 3/4));
                hard = std::min(myTime / 2, soft * 3);
                hard = std::max(1, hard);
            }
            int maxDepth = depth ? depth : 64;
        
            SearchLimits limits = {soft, hard, maxDepth, 0};
            
            pool.startSearch(board, limits, ponder);
            
        }
    }

    void uciLoop(){
        Board board;                               
        board.loadBoardFromFEN(START_FEN);
        pool.resize(1, shared);
        shared.table.resize(16);
        pool.clear();
        std::string line;
        while(std::getline(std::cin, line)){
            std::istringstream ss(line);
            std::string cmd;
            ss >> cmd; 

            if(cmd == "uci"){
                std::cout << "id name MyEngine\n"
                          << "id author Griffith\n"
                          << "option name Hash type spin default 16 min 1 max 16384\n"
                          << "option name Threads type spin default 1 min 1 max 256\n"
                          << "option name Move Overhead type spin default 100 min 0 max 5000\n"
                          << "option name SyzygyPath type string default <empty>\n"
                          << "option name Ponder type check default false\n";
                          #define X(var, name, def, lo, hi) \
                          std::cout << "option name " << name << " type spin default " << def << " min " << lo << " max " << hi << "\n";
                          SEARCH_PARAMS(X)
                          #undef X
                          std::cout << "option name UseFP type check default true\n"
                          << "option name UseRazoring type check default false\n"
                          << "option name UseHistoryPruning type check default true\n"
                          << "option name UseExtensions type check default true\n"
                          << "uciok" << std::endl;
            }
            else if(cmd == "isready") std::cout << "readyok" <<std::endl;
            else if(cmd == "ucinewgame") {pool.waitForSearch(); pool.clear(); board.loadBoardFromFEN(START_FEN); shared.table.clear();}
            else if(cmd == "position") handlePosition(board, ss);
            else if(cmd == "go") handleGo(board, ss);
            else if(cmd == "stop" ) pool.stopSearch();
            else if(cmd == "ponderhit") pool.ponderhit();
            else if(cmd == "setoption") {
                std::string token, name, value;
                ss >> token;                                  
                while (ss >> token && token != "value")
                    name += (name.empty() ? "" : " ") + token;

                ss >> value;

                if(name == "Hash"){pool.waitForSearch(); int v = std::clamp(std::stoi(value), 1, 16384); shared.table.resize(v); mb = v;}
                else if(name == "Threads") {pool.stopSearch(); pool.waitForSearch(); pool.resize(std::clamp(std::stoi(value), 1, 256), shared);}
                else if (name == "Move Overhead") moveOverhead = std::stoi(value);
                #define X(var, pname, def, lo, hi) else if (name == pname) search::params.var = std::stoi(value);
                SEARCH_PARAMS(X)
                #undef X
                else if (name == "UseFP") search::params.useFP = (value == "true");
                else if (name == "UseRazoring") search::params.useRazoring = (value == "true");
                else if (name == "UseHistoryPruning") search::params.useHistoryPruning = (value == "true");
                else if (name == "UseExtensions") search::params.useExtensions = (value == "true");
                else if (name == "SyzygyPath"){
                    if(value.empty() || value == "<empty>") tb_init("");
                    else tb_init(value.c_str());
                    std::cout << "info string Syzygy " << TB_LARGEST << "-man loaded" << std::endl;
                }
                if(name == "LmrBase" || name == "LmrDivisor" || name == "LmrCaptBase" || name == "LmrCaptDiv") search::initLMR();
                if(name.rfind("SeeVal", 0) == 0) search::initSEE();
                }
            else if(cmd == "quit"){
                pool.stopSearch();
                pool.waitForSearch();     
                break;
            }
            
        }
    }

}
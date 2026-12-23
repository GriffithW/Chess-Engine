
#include "uci.h"
#include <random>
#include <algorithm>
#include "datagen.h"

const std::string START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
namespace uci{
    namespace{
        TranspositionTable tt;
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
            std::string token;
            while(ss >> token){
                if(token == "wtime") ss >> wtime;
                else if(token == "btime") ss >> btime;
                else if(token == "winc") ss >> winc;
                else if(token == "binc") ss >> binc;
                else if(token == "depth") ss >> depth;
                else if(token == "movetime") ss >> movetime;
                else if(token == "movestogo") ss >> movestogo;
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


            Move best = search::search(board, soft, hard, maxDepth, tt);
            std::cout << "bestmove " << moveToString(best) << std::endl;
        }
    }

    void uciLoop(){
        Board board;                                            
        board.loadBoardFromFEN(START_FEN);
        tt.resize(16);
        std::string line;

        while(std::getline(std::cin, line)){
            std::istringstream ss(line);
            std::string cmd;
            ss >> cmd; 

            if(cmd == "uci"){
                std::cout << "id name MyEngine\n"
                          << "id author Griffith\n"
                          << "option name Hash type spin default 16 min 1 max 4096\n"
                          << "option name Move Overhead type spin default 100 min 0 max 5000\n"
                          << "option name Threads type spin default 1 min 1 max 1\n"
                          << "option name RfpMargin type spin default 90 min 20 max 200\n"
                          << "option name fpBase type spin default 120 min 40 max 250\n"
                          << "option name fpMult type spin default 90 min 40 max 160\n"
                          << "option name SeeQuietMargin type spin default 45 min 15 max 120\n"
                          << "option name SeeCaptureMargin type spin default 18 min 5 max 60\n"
                          << "option name LmrBase type spin default 76 min 25 max 150\n"
                          << "option name LmrDivisor type spin default 233 min 150 max 350\n"
                          << "option name LmpBase type spin default 3 min 1 max 8\n"
                          << "option name NullMoveReduction type spin default 3 min 2 max 5\n"
                          << "option name HistMult type spin default 156 min 100 max 200\n"
                          << "option name HistOffset type spin default 51 min 20 max 100\n"
                          << "option name HistMax type spin default 1514 min 1200 max 1800\n"
                          << "option name AspirationWindow type spin default 25 min 10 max 150\n"
                          << "option name DeltaMargin type spin default 357 min 50 max 800\n"
                          << "option name HistPruneMargin type spin default 2048 min 1000 max 4000\n"
                          << "option name RazorMargin type spin default 250 min 100 max 450\n"
                          << "option name DoubleMargin type spin default 20 min 5 max 50\n"
                          << "option name DoubleExtLimit type spin default 6 min 2 max 12\n"
                          << "option name LmrPv type spin default 1024 min 0 max 2048\n"
                          << "option name LmrImproving type spin default 1024 min 0 max 2048\n"
                          << "option name LmrHistDiv type spin default 8192 min 4096 max 16384\n"
                          << "option name RfpImproving type spin default 90 min 0 max 160\n"
                          << "option name NmpDepthDiv type spin default 3 min 2 max 6\n"
                          << "option name NmpEvalDiv type spin default 200 min 100 max 400\n"
                          << "option name NmpEvalMax type spin default 3 min 1 max 6\n"
                          << "option name LmpMult type spin default 100 min 50 max 200\n"
                          << "option name LmpImpDiv type spin default 200 min 120 max 300\n"
                          << "option name SeBetaMult type spin default 32 min 16 max 64\n"
                          << "option name QsSeeMargin type spin default 0 min -50 max 150\n"
                          << "option name HistMalusMult type spin default 156 min 80 max 300\n"
                          << "option name HistMalusOffset type spin default 51 min 0 max 150\n"
                          << "option name HistMalusMax type spin default 1514 min 800 max 2500\n"
                          << "option name CaptHistMult type spin default 156 min 80 max 300\n"
                          << "option name CaptHistOffset type spin default 51 min 0 max 150\n"
                          << "option name CaptHistMax type spin default 1514 min 800 max 2500\n"
                          << "option name CaptOrderDiv type spin default 8 min 2 max 32\n"
                          << "option name CaptSeeDiv type spin default 64 min 16 max 256\n"
                          << "option name CorrWeightMax type spin default 16 min 8 max 32\n"
                          << "option name AspGrowth type spin default 200 min 130 max 300\n"
                          << "option name UseFP type check default true\n"
                          << "option name UseRazoring type check default false\n"
                          << "option name UseHistoryPruning type check default true\n"
                          << "option name UseExtensions type check default true\n"
                          << "uciok" << std::endl;
            }
            else if(cmd == "isready") std::cout << "readyok" <<std::endl;
            else if(cmd == "ucinewgame") {board.loadBoardFromFEN(START_FEN); tt.resize(mb); search::clearHistory();}
            else if(cmd == "position") handlePosition(board, ss);
            else if(cmd == "go") handleGo(board, ss);
            else if (cmd == "setoption") {
                std::string token, name, value;
                ss >> token;                                  
                while (ss >> token && token != "value")
                    name += (name.empty() ? "" : " ") + token;

                ss >> value;

                if(name == "Hash"){tt.resize(std::clamp(std::stoi(value), 1, 4096)); mb = std::stoi(value);}
                else if (name == "Move Overhead") moveOverhead = std::stoi(value);
                else if (name == "RfpMargin") search::params.rfpMargin = std::stoi(value);
                else if (name == "fpMult") search::params.fpMult = std::stoi(value);
                else if (name == "fpBase") search::params.fpBase = std::stoi(value);
                else if (name == "SeeQuietMargin") search::params.seeQuietMargin = std::stoi(value);
                else if (name == "SeeCaptureMargin") search::params.seeCaptureMargin = std::stoi(value);
                else if (name == "LmrBase") {search::params.lmrBase = std::stoi(value); search::initLMR();}
                else if (name == "LmrDivisor") {search::params.lmrDivisor = std::stoi(value); search::initLMR();}
                else if (name == "LmpBase") search::params.lmpBase = std::stoi(value); 
                else if (name == "NullMoveReduction") search::params.nullMoveReduction = std::stoi(value);
                else if (name == "HistMult") search::params.histMult = std::stoi(value);
                else if (name == "HistOffset") search::params.histOffset = std::stoi(value);
                else if (name == "HistMax") search::params.histMax = std::stoi(value);
                else if (name == "AspirationWindow") search::params.aspirationWindow = std::stoi(value);
                else if (name == "DeltaMargin") search::params.deltaMargin = std::stoi(value);
                else if (name == "HistPruneMargin") search::params.histPruneMargin = std::stoi(value);
                else if (name == "RazorMargin") search::params.razorMargin = std::stoi(value);
                else if (name == "DoubleMargin") search::params.doubleMargin = std::stoi(value);
                else if (name == "DoubleExtLimit") search::params.doubleExtLimit = std::stoi(value);
                else if (name == "LmrPv") search::params.lmrPv = std::stoi(value);
                else if (name == "LmrImproving") search::params.lmrImproving = std::stoi(value);
                else if (name == "LmrHistDiv") search::params.lmrHistDiv = std::stoi(value);
                else if (name == "RfpImproving") search::params.rfpImproving = std::stoi(value);
                else if (name == "NmpDepthDiv") search::params.nmpDepthDiv = std::stoi(value);
                else if (name == "NmpEvalDiv") search::params.nmpEvalDiv = std::stoi(value);
                else if (name == "NmpEvalMax") search::params.nmpEvalMax = std::stoi(value);
                else if (name == "LmpMult") search::params.lmpMult = std::stoi(value);
                else if (name == "LmpImpDiv") search::params.lmpImpDiv = std::stoi(value);
                else if (name == "SeBetaMult") search::params.seBetaMult = std::stoi(value);
                else if (name == "QsSeeMargin") search::params.qsSeeMargin = std::stoi(value);
                else if (name == "HistMalusMult") search::params.histMalusMult = std::stoi(value);
                else if (name == "HistMalusMax") search::params.histMalusMax = std::stoi(value);
                else if (name == "CaptHistMult") search::params.captHistMult = std::stoi(value);
                else if (name == "CaptHistMax") search::params.captHistMax = std::stoi(value);
                else if (name == "CaptHistOffset") search::params.captHistOffset = std::stoi(value);
                else if (name == "HistMalusOffset") search::params.histMalusOffset = std::stoi(value);
                else if (name == "CaptOrderDiv") search::params.captOrderDiv = std::stoi(value);
                else if (name == "CaptSeeDiv") search::params.captSeeDiv = std::stoi(value);
                else if (name == "CorrWeightMax") search::params.corrWeightMax = std::stoi(value);
                else if (name == "AspGrowth") search::params.aspGrowth = std::stoi(value);
                else if (name == "UseFP") search::params.useFP = (value == "true");
                else if (name == "UseRazoring") search::params.useRazoring = (value == "true");
                else if (name == "UseHistoryPruning") search::params.useHistoryPruning = (value == "true");
                else if (name == "UseExtensions") search::params.useExtensions = (value == "true");
                }
            else if(cmd == "quit") break;
            
        }
    }

}
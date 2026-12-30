#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include "fathom/tbprobe.h"
#include "board.h"
#include "attacks.h"
#include <cstdlib>
#include <iostream>
#include "movegen.h"
#include <chrono>
#include "uci.h"
#include <cstdio>
#include <string>
#include "search.h"
#include "evaluate.h"
#include "datagen.h"
#include "history.h"
#include "thread_pool.h"
#include "tb.h"


int nodes = 0;
void testMakeUnmake(Board& board, int depth) {
    if (depth == 0) return;
    
    MoveList moves;
    movegen::generateMoves(board, moves);

    for (int i = 0; i < moves.count; i++) {
        Move m = moves.moves[i];
        Board before = board;

        board.makeMove(m);
        if(board.isCheck(board.sideToMove() == WHITE ? BLACK : WHITE)){
            board.unmakeMove(m);
            continue;
        }

        //board.print();
        testMakeUnmake(board, depth - 1);
        nodes++;
        board.unmakeMove(m);
        if(!(board.hashKey() == board.computeHash())){
            std::cout << "hash mismatch after unmaking " << " in position "<< moveToString(m) <<'\n';
                    std::cout << "board: " << board.hashKey() << " copmute: " << board.computeHash();
                       
                      before.print();
                      std::cout << '\n';
                      board.print();
                      std::cout << '\n' << before.getEnPassant() << "   " << before.castlingRights() << "   " << before.sideToMove();
                      std::cout << '\n' << board.getEnPassant() << "   " << board.castlingRights() << "   " << board.sideToMove();
            std::exit(1);
        }

        if (!(board == before)) {
            std::cout << "Mismatch after unmaking " << " in position "<< moveToString(m) <<'\n';
                       
                      before.print();
                      std::cout << '\n';
                      board.print();
                      std::cout << '\n' << before.getEnPassant() << "   " << before.castlingRights() << "   " << before.sideToMove();
                      std::cout << '\n' << board.getEnPassant() << "   " << board.castlingRights() << "   " << board.sideToMove();
            std::exit(1);
        }
    }
}

uint64_t perft(Board& board, int depth) {
    if (depth == 0) return 1;            // a leaf: count this position

    MoveList moves;
    movegen::generateMoves(board, moves);

    uint64_t nodes = 0;
    for (int i = 0; i < moves.count; i++) {
        Move m = moves.moves[i];
        int mover = board.sideToMove();
        board.makeMove(m);
        if (!board.isCheck(mover))       // legal: mover's king isn't attacked
            nodes += perft(board, depth - 1);
        board.unmakeMove(m);
    }
    return nodes;
}

void perftDivide(Board& board, int depth) {
    MoveList moves;
    movegen::generateMoves(board, moves);

    uint64_t total = 0;
    for (int i = 0; i < moves.count; i++) {
        Move m = moves.moves[i];
        int mover = board.sideToMove();
        board.makeMove(m);
        if (!board.isCheck(mover)) {
            uint64_t n = perft(board, depth - 1);
            std::cout << moveToString(m) << ": " << n << '\n';
            total += n;
        }
        board.unmakeMove(m);
    }
    std::cout << "Total: " << total << '\n';
}

// Searches a fixed set of positions to a fixed depth and reports nodes per second.
// The total node count is the same every run unless the search or evaluation changes.
void bench(int depth, int threads, int hash) {
    const std::string positions[] = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
    };
    Board board;
    SharedState  shared;
    shared.limits.depth = depth;
    ThreadPool pool;
    pool.resize(threads, shared);
    uint64_t totalNodes = 0;
    double totalSeconds = 0;
    shared.table.resize(hash);
    for (const std::string& fen : positions) {
        board.loadBoardFromFEN(fen);
        pool.waitForSearch();
        uint64_t searched = 0;
        auto start = std::chrono::steady_clock::now();
        pool.startSearch(board, shared.limits, false);
        SearchResult res = pool.result();
        std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
        searched = res.nodes;
        totalNodes += searched;
        totalSeconds += elapsed.count();
    }

    std::printf("\nDepth: %d\nNodes: %llu\nTime:  %.2f s\nNPS:   %.0f\n", depth,
                static_cast<unsigned long long>(totalNodes), totalSeconds, totalNodes / totalSeconds);
}

int main(int argc, char* argv[]){
    #ifdef _WIN32
        PROCESS_POWER_THROTTLING_STATE state{};
        state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
        state.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
        state.StateMask = 0;
        SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof(state));
    #endif
    #ifdef NDEBUG
        //std::cout << "Release build\n";
    #else
        std::cout << "Debug1 build\n";
    #endif
    search::initLMR();
    
    evaluate::initPassedMasks();
    nnue::initKingBucketTable();
    attacks::init();
    zobrist::zobristHashInit();
    
    nnue::loadEmbedded();
    //auto start = std::chrono::steady_clock::now();
    Board board;
    //"rnbqkbnr/pppprrpp/8/8/8/8/PPPP4/RNBQK2R w - - 0 1"
    //"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"
    //r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq -
    board.loadBoardFromFEN("rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8");
    //board.print();
    if(argc >= 4 && std::string(argv[1]) == "datagen"){
        if(!tb_init("syzygy")) std::cerr << "info string failed to initialize Syzgy\n";
        std::cerr << "TB largest: " << TB_LARGEST << "\n";
        int games = std::stoi(argv[2]);
        int id    = std::stoi(argv[3]);
        std::string path = "data/gen_" + std::to_string(id) + ".viri";
        uint64_t seed = std::chrono::steady_clock::now().time_since_epoch().count() ^ (id * 0x9E3779B97F4A7C15ull);
        Datagen dg;
        dg.genData(games, path, seed);
        return 0;
    }
    
    
    if (argc > 1 && std::string(argv[1]) == "bench") {
        int depth = argc > 2 ? std::atoi(argv[2]) : 14;
        int threads = argc > 3 ? std::clamp(std::atoi(argv[3]), 1, 8) : 1;
        int hash = argc > 4 ? std::clamp(std::atoi(argv[4]), 16, 4096) : 16;
        bench(depth > 0 ? depth : 14, threads > 0 ? threads : 1, hash);
        return 0;
    }



    //std::cout << board.isCheck(WHITE);
    //std::cout << '\n'; 
    //printBB(WK_EMPTY);
    //testMakeUnmake(board, 3);
    //perftDivide(board, 5);

    //board.print();

    //auto end = std::chrono::steady_clock::now();

    //auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    uci::uciLoop();
    //std::cout << "Elapsed time: " << duration.count() << " microseconds\n";
    return 0;
}

//cute chess tournament test

// @echo off
// "C:\Program Files (x86)\Cute Chess\cutechess-cli.exe" ^
//   -engine name=new  cmd=versions\engine_v12.exe ^
//   -engine name=base cmd=versions\engine_v11_TUNED.exe ^
//   -each proto=uci tc=8+0.08 option.Hash=32 "option.Move Overhead=50" ^
//   -openings file=C:\Users\Gargl\workspace\engines\books\8moves_v3.pgn format=pgn order=random ^
//   -repeat -games 2 -rounds 20000 ^
//   -sprt elo0=0 elo1=5 alpha=0.05 beta=0.05 ^
//   -concurrency 8 -recover -ratinginterval 20 ^
//   -pgnout sprt_games.pgn
// pause


// @echo off
// "C:\Program Files (x86)\Cute Chess\cutechess-cli.exe" ^
//   -engine name=new  cmd=versions\engine_v11_TUNED.exe ^
//   -engine name=sf2750 cmd=versions\stockfish.exe option.UCI_LimitStrength=true option.UCI_Elo=2750 ^
//   -each proto=uci tc=8+0.08 option.Hash=32 "option.Move Overhead=50" ^
//   -openings file=C:\Users\Gargl\workspace\engines\books\8moves_v3.pgn format=pgn order=random ^
//   -repeat -games 2 -rounds 20000 ^
//   -sprt elo0=0 elo1=5 alpha=0.05 beta=0.05 ^
//   -concurrency 8 -recover -ratinginterval 20 ^
//   -pgnout sf_games.pgn
// pause

// Score of new vs sf2600: 128 - 84 - 38  [0.588] 250
// ...      new playing White: 64 - 40 - 21  [0.596] 125
// ...      new playing Black: 64 - 44 - 17  [0.580] 125
// ...      White vs Black: 108 - 104 - 38  [0.508] 250
// Elo difference: 61.8 +/- 40.3, LOS: 99.9 %, DrawRatio: 15.2 %
// SPRT: llr 0 (0.0%), lbound -inf, ubound inf

// Player: new
//    "Draw by 3-fold repetition": 8
//    "Draw by fifty moves rule": 19
//    "Draw by insufficient mating material": 10
//    "Draw by stalemate": 1
//    "Loss: Black mates": 40
//    "Loss: White mates": 44
//    "Win: Black mates": 64
//    "Win: White mates": 64
// Player: sf2600


// cp "C:/Users/Gargl/AppData/Local/Temp/claude/s/911831990668/scratchpad/fix.awk" tools/fix_data.awk
// cat data/gen_*.txt | tr -d '\r' | awk -f tools/fix_data.awk > data/all.txt


//-march=native


// 21..34 | ForEach-Object {
//     Start-Process versions\engine_v12DATAGEN.exe -ArgumentList "datagen 1000000 $_" -WorkingDirectory $PWD -WindowStyle Hidden
// }



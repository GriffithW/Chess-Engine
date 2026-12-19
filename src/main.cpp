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
void bench(int depth) {
    const std::string positions[] = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
    };

    uint64_t totalNodes = 0;
    double totalSeconds = 0;

    for (const std::string& fen : positions) {
        Board board;
        board.loadBoardFromFEN(fen);
        TranspositionTable table;        // fresh table, so positions don't affect each other
        table.resize(16);

        uint64_t searched = 0;
        auto start = std::chrono::steady_clock::now();
        search::search(board, 0, depth, table, &searched);
        std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;

        totalNodes += searched;
        totalSeconds += elapsed.count();
    }

    std::printf("\nDepth: %d\nNodes: %llu\nTime:  %.2f s\nNPS:   %.0f\n", depth,
                static_cast<unsigned long long>(totalNodes), totalSeconds, totalNodes / totalSeconds);
}

int main(int argc, char* argv[]){
    #ifdef NDEBUG
        //std::cout << "Release build\n";
    #else
        std::cout << "Debug build\n";
    #endif
    evaluate::initPassedMasks();
    search::initLMR();
    //auto start = std::chrono::steady_clock::now();
    Board board;
    //"rnbqkbnr/pppprrpp/8/8/8/8/PPPP4/RNBQK2R w - - 0 1"
    //"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"
    //r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq -
    board.loadBoardFromFEN("rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8");
    //board.print();
    attacks::init();
    if (argc > 1 && std::string(argv[1]) == "bench") {
        int depth = argc > 2 ? std::atoi(argv[2]) : 8;
        bench(depth > 0 ? depth : 8);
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
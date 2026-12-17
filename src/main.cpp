#include "board.h"
#include "attacks.h"
#include <cstdlib>
#include <iostream>
#include "movegen.h"
#include <chrono>
#include "uci.h"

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

int main(){
    #ifdef NDEBUG
        //std::cout << "Release build\n";
    #else
        std::cout << "Debug build\n";
    #endif

    //auto start = std::chrono::steady_clock::now();
    Board board;
    //"rnbqkbnr/pppprrpp/8/8/8/8/PPPP4/RNBQK2R w - - 0 1"
    //"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"
    //r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq -
    board.loadBoardFromFEN("rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8");
    //board.print();
    attacks::init();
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
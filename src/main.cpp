#include "board.h"
#include "attacks.h"

int main(){
    Board board;
    board.loadBoardFromFEN("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
    board.print();

    attacks::init();

    Bitboard moves = attacks::bishop(board.occupied(), 36);
    printBB(board.occupied());
    printBB(moves);
}
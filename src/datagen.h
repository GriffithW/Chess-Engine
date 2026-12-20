#pragma once
#include "bitboard.h"
#include "movegen.h"
#include "board.h"
#include "search.h"
#include <random>
class Datagen{

    public:
        void genData(int n, const std::string& path, uint64_t seed);

    private:
        std::random_device rd;
        std::mt19937 gen{rd()};
        Board board;
        bool playRandomMove();

    
};
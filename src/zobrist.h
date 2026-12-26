#pragma once
#include "bitboard.h"
#include <random>


namespace zobrist{
    inline uint64_t PIECE_KEYS[2][6][64];

    inline uint64_t SIDE_KEY;

    inline uint64_t EP_KEYS[8];
    inline uint64_t CASTLE_KEYS[16];


inline void zobristHashInit(){
        std::mt19937_64 rng(0x9E3779B97F4A7C15ULL);
        for(auto& color : PIECE_KEYS){
            for(auto& type : color){
                for(auto& key : type){
                    key = rng();
                }
            }
        }
        SIDE_KEY = rng();

        for(auto& key : EP_KEYS) key = rng();
        for(auto& key : CASTLE_KEYS) key = rng();
    }
}
#pragma once
#include "bitboard.h"
#include <cstdint>
#include <string>

namespace nnue{
    constexpr int INPUTS = 768;
    constexpr int H = 128;
    constexpr int QA = 255;
    constexpr int QB = 64;
    constexpr int SCALE = 400;

    struct Network {
        alignas(64) int16_t ftWeights[INPUTS][H];
        alignas(64) int16_t ftBias[H];
        alignas(64) int16_t outWeights[2 * H];
        int16_t outBias;
    };

    struct Accumulator {
        alignas(64) int16_t v[2][H];
        bool operator==(const Accumulator&) const = default;
    };

    extern Network net;
    void loadEmbedded();
    bool load(const std::string& path);
    void initRandom(uint32_t seed);

    int featureIndex(int perspective, int color, int type, int sq);
    void add(Accumulator& acc, int color, int type, int sq);
    void sub(Accumulator& acc, int color, int type, int sq);
    int evaluate(const Accumulator& acc, int sideToMove);

}
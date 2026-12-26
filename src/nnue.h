#pragma once
#include "bitboard.h"
#include <cstdint>
#include <string>
class Board;
#if defined(__AVX2__) || defined(__ARM_NEON)
#define NNUE_SIMD
#endif

namespace nnue{
    constexpr int INPUTS = 768;
    constexpr int H = 256;
    constexpr int QA = 255;
    constexpr int QB = 64;
    constexpr int SCALE = 400;
    constexpr int BUCKETS = 8;
    struct Network {
        alignas(64) int16_t ftWeights[INPUTS][H];
        alignas(64) int16_t ftBias[H];
        alignas(64) int16_t outWeights[BUCKETS][2 * H];
        alignas(64) int16_t outBias[BUCKETS];
    };

    struct Accumulator {
        alignas(64) int16_t v[2][H];
        bool operator==(const Accumulator&) const = default;
    };
    struct Delta {
        int addCount = 0, subCount = 0;
        int addColor[2], addType[2], addSq[2];
        int subColor[2], subType[2], subSq[2];

        void clear() {addCount = subCount = 0; }
        void addPiece(int c, int t, int s) {addColor[addCount] = c; addType[addCount] = t; addSq[addCount++] = s;}
        void subPiece(int c, int t, int s) {subColor[subCount] = c; subType[subCount] = t; subSq[subCount++] = s;}

    };
    extern Network net;
    
    void initKingBucketTable();
    void loadEmbedded();
    bool load(const std::string& path);
    void initRandom(uint32_t seed);

    int featureIndex(int perspective, int color, int type, int sq);

    #if defined(NNUE_SIMD)
    void addSub(const int16_t* parent, int16_t* child, const int16_t* addRow, const int16_t* subRow);
    void apply(const Accumulator& parent, Accumulator& child, const Delta& d);
    
    int64_t screluDot(const int16_t* acc, const int16_t* weights);
    #endif
    void add(Accumulator& acc, int color, int type, int sq);
    void sub(Accumulator& acc, int color, int type, int sq);
    int evaluate(const Accumulator& acc, int sideToMove, int bucket);

    int outputBucket(const Board& board);
    


}
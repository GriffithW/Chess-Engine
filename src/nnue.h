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
    constexpr int H = 1024;
    constexpr int QA = 255;
    constexpr int QB = 64;
    constexpr int SCALE = 400;
    constexpr int BUCKETS = 8;
    constexpr int NUM_BUCKETS = 4;
    constexpr bool MIRROR = true;
    constexpr int KING_BUCKET_LAYOUT[32] = {0, 0, 1, 1,
                                            2, 2, 2, 2,
                                            3, 3, 3, 3,
                                            3, 3, 3, 3,
                                            3, 3, 3, 3,
                                            3, 3, 3, 3,
                                            3, 3, 3, 3,
                                            3, 3, 3, 3,};
    struct Network {
        alignas(64) int16_t ftWeights[INPUTS * NUM_BUCKETS][H];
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
    struct FinnyEntry {
        alignas(64) int16_t acc[H];
        Bitboard pieces[2][6];
    };

    struct FinnyTable {
        FinnyEntry e[2][NUM_BUCKETS][2];
        void reset();
    };
        
    struct AccEntry{
        Accumulator acc;
        Delta delta;
        bool computed[2];
        bool needsRefresh[2];
    };

    int bucketOf(const Board& b, int p);
    bool mirrorOf(const Board& b, int p);
    void initKingBucketTable();
    void refreshFromFinny(const Board& b, FinnyTable& ft, Accumulator& out, int p);
    void loadEmbedded();
    bool load(const std::string& path);
    void initRandom(uint32_t seed);

    #if defined(NNUE_SIMD)
    void addSub(const int16_t* parent, int16_t* child, const int16_t* addRow, const int16_t* subRow);
    void applyPerspective(int p, const Accumulator& parent, Accumulator& child, const Delta& d, const Board& b);
    
    int64_t screluDot(const int16_t* us, const int16_t* them, const int16_t* weights);
    #endif
    void add(Accumulator& acc, int color, int type, int sq, const Board& b);
    void sub(Accumulator& acc, int color, int type, int sq, const Board& b);
    int evaluate(AccEntry* stack, int accTop, const Board& b, FinnyTable& ft);

    int outputBucket(const Board& board);
    void lazyUpdate(AccEntry* stack, int top, int color, const Board& b, FinnyTable& ft);
    void applyPerspective(int p, const Accumulator& parent, Accumulator& child, const Delta& d, const Board& b);


}
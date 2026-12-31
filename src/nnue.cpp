#include "nnue.h"
#include <algorithm>
#include <fstream>
#include <random>
#include <cstring>
#include <cstdlib>
#include <iostream>
#if defined(__AVX2__)
#include <immintrin.h>
#elif defined(__ARM_NEON)
#include <arm_neon.h>
#endif
#include "board.h"

namespace nnue {
    Network net;
    int EXPANDED_KINGS[64]{};
    int featureIndex(int perspective, int color, int type, int sq, bool mirrored, int bucket){
        if(mirrored) sq ^= 7;
        if(perspective == WHITE){
            sq ^= 56;
        }
        int rel = (color == perspective) ? 0 : 1;
        return INPUTS * bucket + rel * 384 + type * 64 + sq;
    }

    bool mirrorOf(const Board& b, int p) { return b.isMirrored(p); }
    int bucketOf(const Board& b, int p) {
        Bitboard k = b.getPieceType(KING, p);
        if(!k) return 0;
        int ksq = getLSB(k);
        int rel = (p == WHITE) ? ksq ^ 56 : ksq;
        return EXPANDED_KINGS[rel]; 
    }

    
    int MIRROR_INDEXES[8] = {0, 1, 2, 3, 3, 2, 1, 0};
    void initKingBucketTable(){
        for(int i = 0; i < 64; i++){
            EXPANDED_KINGS[i] = KING_BUCKET_LAYOUT[(i / 8) * 4 + MIRROR_INDEXES[i % 8]];
        }
    }

#if defined(__AVX2__)
    void addRow(int16_t* acc, const int16_t* row){
        for(int i = 0; i < H; i += 16){
            __m256i v = _mm256_load_si256(reinterpret_cast<const __m256i*>(acc + i));
            v = _mm256_add_epi16(v, _mm256_load_si256(reinterpret_cast<const __m256i*>(row + i)));
            _mm256_store_si256(reinterpret_cast<__m256i*>(acc + i), v);
        }
    }
    void subRow(int16_t* acc, const int16_t* row){
        for(int i = 0; i < H; i += 16){
            __m256i v = _mm256_load_si256(reinterpret_cast<const __m256i*>(acc + i));
            v = _mm256_sub_epi16(v, _mm256_load_si256(reinterpret_cast<const __m256i*>(row + i)));
            _mm256_store_si256(reinterpret_cast<__m256i*>(acc + i), v);
        }
    }
    void addSub(const int16_t* parent, int16_t* child, const int16_t* addRow, const int16_t* subRow){
        for(int i = 0; i < H; i += 64){
            __m256i v0 = _mm256_load_si256(reinterpret_cast<const __m256i*>(parent + i));
            __m256i v1 = _mm256_load_si256(reinterpret_cast<const __m256i*>(parent + i + 16));
            __m256i v2 = _mm256_load_si256(reinterpret_cast<const __m256i*>(parent + i + 32));
            __m256i v3 = _mm256_load_si256(reinterpret_cast<const __m256i*>(parent + i + 48));

            v0 = _mm256_add_epi16(v0, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow + i)));
            v1 = _mm256_add_epi16(v1, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow + i + 16)));
            v2 = _mm256_add_epi16(v2, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow + i + 32)));
            v3 = _mm256_add_epi16(v3, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow + i + 48)));

            v0 = _mm256_sub_epi16(v0, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow + i)));
            v1 = _mm256_sub_epi16(v1, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow + i + 16)));
            v2 = _mm256_sub_epi16(v2, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow + i + 32)));
            v3 = _mm256_sub_epi16(v3, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow + i + 48)));

            _mm256_store_si256(reinterpret_cast<__m256i*>(child + i), v0);
            _mm256_store_si256(reinterpret_cast<__m256i*>(child + i + 16), v1);
            _mm256_store_si256(reinterpret_cast<__m256i*>(child + i + 32), v2);
            _mm256_store_si256(reinterpret_cast<__m256i*>(child + i + 48), v3);
        }
    }

    void addSubSub(const int16_t* parent, int16_t* child, const int16_t* addRow, const int16_t* subRow0, const int16_t* subRow1){
        for(int i = 0; i < H; i += 64){
            __m256i v0 = _mm256_load_si256(reinterpret_cast<const __m256i*>(parent + i));
            __m256i v1 = _mm256_load_si256(reinterpret_cast<const __m256i*>(parent + i + 16));
            __m256i v2 = _mm256_load_si256(reinterpret_cast<const __m256i*>(parent + i + 32));
            __m256i v3 = _mm256_load_si256(reinterpret_cast<const __m256i*>(parent + i + 48));

            v0 = _mm256_add_epi16(v0, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow + i)));
            v1 = _mm256_add_epi16(v1, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow + i + 16)));
            v2 = _mm256_add_epi16(v2, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow + i + 32)));
            v3 = _mm256_add_epi16(v3, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow + i + 48)));

            v0 = _mm256_sub_epi16(v0, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow0 + i)));
            v1 = _mm256_sub_epi16(v1, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow0 + i + 16)));
            v2 = _mm256_sub_epi16(v2, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow0 + i + 32)));
            v3 = _mm256_sub_epi16(v3, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow0 + i + 48)));

            v0 = _mm256_sub_epi16(v0, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow1 + i)));
            v1 = _mm256_sub_epi16(v1, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow1 + i + 16)));
            v2 = _mm256_sub_epi16(v2, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow1 + i + 32)));
            v3 = _mm256_sub_epi16(v3, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow1 + i + 48)));
            
            _mm256_store_si256(reinterpret_cast<__m256i*>(child + i), v0);
            _mm256_store_si256(reinterpret_cast<__m256i*>(child + i + 16), v1);
            _mm256_store_si256(reinterpret_cast<__m256i*>(child + i + 32), v2);
            _mm256_store_si256(reinterpret_cast<__m256i*>(child + i + 48), v3);
        }
    }

    void addAddSubSub(const int16_t* parent, int16_t* child, const int16_t* addRow0, const int16_t* addRow1, const int16_t* subRow0, const int16_t* subRow1){
        for(int i = 0; i < H; i += 64){
            __m256i v0 = _mm256_load_si256(reinterpret_cast<const __m256i*>(parent + i));
            __m256i v1 = _mm256_load_si256(reinterpret_cast<const __m256i*>(parent + i + 16));
            __m256i v2 = _mm256_load_si256(reinterpret_cast<const __m256i*>(parent + i + 32));
            __m256i v3 = _mm256_load_si256(reinterpret_cast<const __m256i*>(parent + i + 48));

            v0 = _mm256_add_epi16(v0, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow0 + i)));
            v1 = _mm256_add_epi16(v1, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow0 + i + 16)));
            v2 = _mm256_add_epi16(v2, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow0 + i + 32)));
            v3 = _mm256_add_epi16(v3, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow0 + i + 48)));

            v0 = _mm256_add_epi16(v0, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow1 + i)));
            v1 = _mm256_add_epi16(v1, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow1 + i + 16)));
            v2 = _mm256_add_epi16(v2, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow1 + i + 32)));
            v3 = _mm256_add_epi16(v3, _mm256_load_si256(reinterpret_cast<const __m256i*>(addRow1 + i + 48)));

            v0 = _mm256_sub_epi16(v0, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow0 + i)));
            v1 = _mm256_sub_epi16(v1, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow0 + i + 16)));
            v2 = _mm256_sub_epi16(v2, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow0 + i + 32)));
            v3 = _mm256_sub_epi16(v3, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow0 + i + 48)));

            v0 = _mm256_sub_epi16(v0, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow1 + i)));
            v1 = _mm256_sub_epi16(v1, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow1 + i + 16)));
            v2 = _mm256_sub_epi16(v2, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow1 + i + 32)));
            v3 = _mm256_sub_epi16(v3, _mm256_load_si256(reinterpret_cast<const __m256i*>(subRow1 + i + 48)));
            
            _mm256_store_si256(reinterpret_cast<__m256i*>(child + i), v0);
            _mm256_store_si256(reinterpret_cast<__m256i*>(child + i + 16), v1);
            _mm256_store_si256(reinterpret_cast<__m256i*>(child + i + 32), v2);
            _mm256_store_si256(reinterpret_cast<__m256i*>(child + i + 48), v3);
        }
    }

    int64_t screluDot(const int16_t* us, const int16_t* them, const int16_t* weights){
        const __m256i zero = _mm256_setzero_si256();
        const __m256i qa = _mm256_set1_epi16(QA);

        auto step = [&](__m256i& s, const int16_t* acc, const int16_t* w){
            __m256i v = _mm256_load_si256((const __m256i*)acc);
            v = _mm256_min_epi16(_mm256_max_epi16(v, zero), qa);
            __m256i vw = _mm256_mullo_epi16(v, _mm256_load_si256((const __m256i*)w));
            s = _mm256_add_epi32(s, _mm256_madd_epi16(v, vw));
        };
        __m256i s0 = zero, s1 = zero, s2 = zero, s3 = zero; 
        for(int i = 0; i < H; i += 32){
            step(s0, us + i, weights + i);
            step(s1, us + i + 16, weights + i + 16);
            step(s2, them + i, weights + i + H);
            step(s3, them + i + 16, weights + i + 16 + H);
        }
        __m256i sum = _mm256_add_epi32(_mm256_add_epi32(s0, s1), _mm256_add_epi32(s2, s3));
        __m256i lo  = _mm256_cvtepi32_epi64(_mm256_castsi256_si128(sum));
        __m256i hi  = _mm256_cvtepi32_epi64(_mm256_extracti128_si256(sum, 1));
        __m256i s64 = _mm256_add_epi64(lo, hi);
        __m128i s   = _mm_add_epi64(_mm256_castsi256_si128(s64), _mm256_extracti128_si256(s64, 1));
        s = _mm_add_epi64(s, _mm_unpackhi_epi64(s, s));
        return _mm_cvtsi128_si64(s);
    }
    #elif defined(__ARM_NEON)
        void addRow(int16_t* acc, const int16_t* row){
            for(int i = 0; i < H; i += 8) 
                vst1q_s16(acc + i, vaddq_s16(vld1q_s16(acc + i), vld1q_s16(row + i)));
            }
        void subRow(int16_t* acc, const int16_t* row){
            for(int i = 0; i < H; i += 8) 
                vst1q_s16(acc + i, vsubq_s16(vld1q_s16(acc + i), vld1q_s16(row + i)));
            
        }
        void addSub(const int16_t* parent, int16_t* child, const int16_t* addRow, const int16_t* subRow){
            for(int i = 0; i < H; i += 32){
                int16x8_t v0 = vld1q_s16(parent + i);
                int16x8_t v1 = vld1q_s16(parent + i + 8);
                int16x8_t v2 = vld1q_s16(parent + i + 16);
                int16x8_t v3 = vld1q_s16(parent + i + 24);
                v0 = vaddq_s16(v0, vld1q_s16(addRow + i));
                v1 = vaddq_s16(v1, vld1q_s16(addRow + i + 8));
                v2 = vaddq_s16(v2, vld1q_s16(addRow + i + 16));
                v3 = vaddq_s16(v3, vld1q_s16(addRow + i + 24));
                v0 = vsubq_s16(v0, vld1q_s16(subRow + i));
                v1 = vsubq_s16(v1, vld1q_s16(subRow + i + 8));
                v2 = vsubq_s16(v2, vld1q_s16(subRow + i + 16));
                v3 = vsubq_s16(v3, vld1q_s16(subRow + i + 24));
                vst1q_s16(child + i, v0);
                vst1q_s16(child + i + 8, v1);
                vst1q_s16(child + i + 16, v2);
                vst1q_s16(child + i + 24, v3);
            }
        }
        void addSubSub(const int16_t* parent, int16_t* child, const int16_t* addRow, const int16_t* subRow1, const int16_t* subRow2){
            for(int i = 0; i < H; i += 32){
                int16x8_t v0 = vld1q_s16(parent + i);
                int16x8_t v1 = vld1q_s16(parent + i + 8);
                int16x8_t v2 = vld1q_s16(parent + i + 16);
                int16x8_t v3 = vld1q_s16(parent + i + 24);
                v0 = vaddq_s16(v0, vld1q_s16(addRow + i));
                v1 = vaddq_s16(v1, vld1q_s16(addRow + i + 8));
                v2 = vaddq_s16(v2, vld1q_s16(addRow + i + 16));
                v3 = vaddq_s16(v3, vld1q_s16(addRow + i + 24));
                v0 = vsubq_s16(v0, vld1q_s16(subRow1 + i));
                v1 = vsubq_s16(v1, vld1q_s16(subRow1 + i + 8));
                v2 = vsubq_s16(v2, vld1q_s16(subRow1 + i + 16));
                v3 = vsubq_s16(v3, vld1q_s16(subRow1 + i + 24));
                v0 = vsubq_s16(v0, vld1q_s16(subRow2 + i));
                v1 = vsubq_s16(v1, vld1q_s16(subRow2 + i + 8));
                v2 = vsubq_s16(v2, vld1q_s16(subRow2 + i + 16));
                v3 = vsubq_s16(v3, vld1q_s16(subRow2 + i + 24));
                vst1q_s16(child + i, v0);
                vst1q_s16(child + i + 8, v1);
                vst1q_s16(child + i + 16, v2);
                vst1q_s16(child + i + 24, v3);
            }
        }
        void addAddSubSub(const int16_t* parent, int16_t* child, const int16_t* addRow1, const int16_t* addRow2, const int16_t* subRow1, const int16_t* subRow2){
            for(int i = 0; i < H; i += 32){
                int16x8_t v0 = vld1q_s16(parent + i);
                int16x8_t v1 = vld1q_s16(parent + i + 8);
                int16x8_t v2 = vld1q_s16(parent + i + 16);
                int16x8_t v3 = vld1q_s16(parent + i + 24);
                v0 = vaddq_s16(v0, vld1q_s16(addRow1 + i));
                v1 = vaddq_s16(v1, vld1q_s16(addRow1 + i + 8));
                v2 = vaddq_s16(v2, vld1q_s16(addRow1 + i + 16));
                v3 = vaddq_s16(v3, vld1q_s16(addRow1 + i + 24));
                v0 = vaddq_s16(v0, vld1q_s16(addRow2 + i));
                v1 = vaddq_s16(v1, vld1q_s16(addRow2 + i + 8));
                v2 = vaddq_s16(v2, vld1q_s16(addRow2 + i + 16));
                v3 = vaddq_s16(v3, vld1q_s16(addRow2 + i + 24));
                v0 = vsubq_s16(v0, vld1q_s16(subRow1 + i));
                v1 = vsubq_s16(v1, vld1q_s16(subRow1 + i + 8));
                v2 = vsubq_s16(v2, vld1q_s16(subRow1 + i + 16));
                v3 = vsubq_s16(v3, vld1q_s16(subRow1 + i + 24));
                v0 = vsubq_s16(v0, vld1q_s16(subRow2 + i));
                v1 = vsubq_s16(v1, vld1q_s16(subRow2 + i + 8));
                v2 = vsubq_s16(v2, vld1q_s16(subRow2 + i + 16));
                v3 = vsubq_s16(v3, vld1q_s16(subRow2 + i + 24));
                vst1q_s16(child + i, v0);
                vst1q_s16(child + i + 8, v1);
                vst1q_s16(child + i + 16, v2);
                vst1q_s16(child + i + 24, v3);
            }
        }
        int64_t screluDot(const int16_t* us, const int16_t* them, const int16_t* weights){
            const int16x8_t zeros = vdupq_n_s16(0);
            const int16x8_t qa = vdupq_n_s16(QA);
            int32x4_t s0 = vdupq_n_s32(0), s1 = s0, s2 = s0, s3 = s0;
            int32x4_t s4 = s0, s5 = s0, s6 = s0, s7 = s0;
            for(int i = 0; i < H; i += 16){
                int16x8_t us0 = vminq_s16(vmaxq_s16(vld1q_s16(us + i), zeros), qa);
                int16x8_t us1 = vminq_s16(vmaxq_s16(vld1q_s16(us + i + 8), zeros), qa);
                int16x8_t them0 = vminq_s16(vmaxq_s16(vld1q_s16(them + i), zeros), qa);
                int16x8_t them1 = vminq_s16(vmaxq_s16(vld1q_s16(them + i + 8), zeros), qa);
                int16x8_t usw0 = vmulq_s16(vld1q_s16(weights + i), us0);
                int16x8_t usw1 = vmulq_s16(vld1q_s16(weights + i + 8), us1);
                int16x8_t themw0 = vmulq_s16(vld1q_s16(weights + i + H), them0);
                int16x8_t themw1 = vmulq_s16(vld1q_s16(weights + i + 8 + H), them1);
                s0 = vmlal_s16(s0, vget_low_s16(usw0), vget_low_s16(us0));
                s1 = vmlal_high_s16(s1, usw0, us0);
                s2 = vmlal_s16(s2, vget_low_s16(usw1), vget_low_s16(us1));
                s3 = vmlal_high_s16(s3, usw1, us1);
                s4 = vmlal_s16(s4, vget_low_s16(themw0), vget_low_s16(them0));
                s5 = vmlal_high_s16(s5, themw0, them0);
                s6 = vmlal_s16(s6, vget_low_s16(themw1), vget_low_s16(them1));
                s7 = vmlal_high_s16(s7, themw1, them1);
            }
            int32x4_t sum = vaddq_s32(vaddq_s32(vaddq_s32(s0, s1), vaddq_s32(s2, s3)), vaddq_s32(vaddq_s32(s4, s5), vaddq_s32(s6, s7)));
            return vaddlvq_s32(sum);
        }
    #endif
    #if defined(NNUE_SIMD)
    
    int evaluate(AccEntry* stack, int top, const Board& b, FinnyTable& ft){
        int p = pIdx(b.sideToMove());
        lazyUpdate(stack, top, WHITE, b, ft);
        lazyUpdate(stack, top, BLACK, b, ft);
        const Accumulator& acc = stack[top].acc;
        int stm = b.sideToMove();

        const int16_t* us = acc.v[p];
        const int16_t* them = acc.v[pIdx(stm == WHITE ? BLACK : WHITE)];
        int bucket = outputBucket(b);

        const int16_t* w = net.outWeights[bucket];

        int64_t out = int64_t(screluDot(us, them, w));
        out /= QA;
        out += net.outBias[bucket];
        return static_cast<int>(out * SCALE / (QA * QB));
    }
#else

    void addRow(int16_t* acc, const int16_t* row){ for(int i = 0; i < H; i++) acc[i] += row[i]; }
    void subRow(int16_t* acc, const int16_t* row){ for(int i = 0; i < H; i++) acc[i] -= row[i]; }
   void addSub(const int16_t* parent, int16_t* child, const int16_t* a0, const int16_t* s0){
    for(int i = 0; i < H; i++) child[i] = parent[i] + a0[i] - s0[i];
}
void addSubSub(const int16_t* parent, int16_t* child, const int16_t* a0, const int16_t* s0, const int16_t* s1){
    for(int i = 0; i < H; i++) child[i] = parent[i] + a0[i] - s0[i] - s1[i];
}
void addAddSubSub(const int16_t* parent, int16_t* child, const int16_t* a0, const int16_t* a1, const int16_t* s0, const int16_t* s1){
    for(int i = 0; i < H; i++) child[i] = parent[i] + a0[i] + a1[i] - s0[i] - s1[i];
}
    int evaluate(AccEntry* stack, int top, const Board& b, FinnyTable& ft){
         int p = pIdx(b.sideToMove());
        lazyUpdate(stack, top, WHITE, b, ft);
        lazyUpdate(stack, top, BLACK, b, ft);
        const Accumulator& acc = stack[top].acc;
        int stm = b.sideToMove();
        int64_t sum = 0;
        const int16_t* us = acc.v[p];
        const int16_t* them = acc.v[stm == WHITE ? 1 : 0];
        int bucket = outputBucket(b);
        for(int i = 0; i < H; i++){
            int32_t u = std::clamp<int32_t>(us[i], 0, QA);
            int32_t t = std::clamp<int32_t>(them[i], 0, QA);
            sum += u * u * net.outWeights[bucket][i];
            sum += t * t * net.outWeights[bucket][H + i];
        }
        sum /= QA;
        sum += net.outBias[bucket];
        return sum * SCALE / (QA * QB);
    }

#endif
        void applyPerspective(int p, const Accumulator& parent, Accumulator& child, const Delta& d, const Board& b){
        
        bool mirrored = mirrorOf(b, p);
        int bucket = bucketOf(b, p);
        int pi = pIdx(p);
        const int16_t* in = parent.v[pi];
        int16_t* out = child.v[pi];

        auto row = [&](int c, int t, int s){
            return net.ftWeights[featureIndex(p, c, t, s, mirrored, bucket)];
        };

        if(d.addCount == 1 && d.subCount == 1){
            addSub(in, out, row(d.addColor[0], d.addType[0], d.addSq[0]),
                            row(d.subColor[0], d.subType[0], d.subSq[0]));
        }
        else if(d.addCount == 1 && d.subCount == 2){
            addSubSub(in, out, row(d.addColor[0], d.addType[0], d.addSq[0]),
                                row(d.subColor[0], d.subType[0], d.subSq[0]),
                                row(d.subColor[1], d.subType[1], d.subSq[1]));
        }
        else{
            addAddSubSub(in, out, row(d.addColor[0], d.addType[0], d.addSq[0]),
                                row(d.addColor[1], d.addType[1], d.addSq[1]),
                                row(d.subColor[0], d.subType[0], d.subSq[0]),
                                row(d.subColor[1], d.subType[1], d.subSq[1]));
        }
        
    }
    void lazyUpdate(AccEntry* stack, int top, int color, const Board& b, FinnyTable& ft){
        
        int pi = pIdx(color);
        if(stack[top].computed[pi]) return;

        int i = top;
        while(!stack[i].computed[pi] && !stack[i].needsRefresh[pi]){
            i--;
        }

        if(!stack[i].computed[pi]){
            refreshFromFinny(b, ft, stack[top].acc, color);
            stack[top].computed[pi] = true;
            return;
        }
        
        for(int j = i; j < top; j++){
            applyPerspective(color, stack[j].acc, stack[j + 1].acc, stack[j + 1].delta, b);
            stack[j + 1].computed[pi] = true;
        }
    }


    void refreshFromFinny(const Board& b, FinnyTable& ft, Accumulator& out, int p){
        bool mirrored = mirrorOf(b, p);
        int bucket = bucketOf(b, p);
        FinnyEntry& e = ft.e[pIdx(p)][bucket][mirrored];

        const int16_t* adds[32]; const int16_t* subs[32];
        int na = 0, ns = 0;
        for(int c : {WHITE, BLACK}){
            for(int t = PAWN; t <= KING; t++){
                Bitboard now = b.getPieceType(t, c);
                Bitboard added = now & ~e.pieces[pIdx(c)][t];
                Bitboard removed = e.pieces[pIdx(c)][t] & ~now;
                while(added) {
                    int sq = getLSB(added);
                    clearBit(added, sq); 
                    adds[na++] = net.ftWeights[featureIndex(p, c, t, sq, mirrored, bucket)];
                }
                while(removed) {
                    int sq = getLSB(removed);
                    clearBit(removed, sq);
                    subs[ns++] = net.ftWeights[featureIndex(p, c, t, sq, mirrored, bucket)];
                }
                e.pieces[pIdx(c)][t] = now;
            }
        }

    int16_t* dst = out.v[pIdx(p)];
    #if defined(__AVX2__)
        constexpr int REGS = 8, TILE = REGS * 16;
        static_assert(H % TILE == 0);
        for(int base = 0; base < H; base += TILE) {
            __m256i r[REGS];
            for(int k = 0; k < REGS; k++) r[k] = _mm256_load_si256((const __m256i*)(e.acc + base + 16 * k));
            for(int a = 0; a < na; a++){
                for(int k = 0; k < REGS; k++) r[k] = _mm256_add_epi16(r[k], _mm256_load_si256((const __m256i*)(adds[a] + base + 16 * k)));
            }
            for(int s = 0; s < ns; s++){
                for(int k = 0; k < REGS; k++) r[k] = _mm256_sub_epi16(r[k], _mm256_load_si256((const __m256i*)(subs[s] + base + 16 * k)));
            }
            for(int k = 0; k < REGS; k++){
                _mm256_store_si256((__m256i*)(e.acc + base + 16 * k), r[k]);
                _mm256_store_si256((__m256i*)(dst + base + 16 * k), r[k]);
            }
        }
    #elif defined(__ARM_NEON)
        constexpr int REGS = 16, TILE = REGS * 8;
        static_assert(H % TILE == 0);
        for(int base = 0; base < H; base += TILE){
            int16x8_t r[REGS];
            for(int k = 0; k < REGS; k++) r[k] = vld1q_s16(e.acc + base + 8 * k);
            for(int a = 0; a < na; a++){
                for(int k = 0; k < REGS; k++) r[k] = vaddq_s16(r[k], vld1q_s16(adds[a] + base + 8 * k));
            }
            for(int s = 0; s < ns; s++){
                for(int k = 0; k < REGS; k++) r[k] = vsubq_s16(r[k], vld1q_s16(subs[s] + base + 8 * k));
            }
            for(int k = 0; k < REGS; k++){
            vst1q_s16(e.acc + base + 8 * k, r[k]);
            vst1q_s16(dst + base + 8 * k, r[k]);
            }
        } 
        
        

    #else
            for(int a = 0; a < na; a++) addRow(e.acc, adds[a]);
            for(int s = 0; s < ns; s++) subRow(e.acc, subs[s]);
            std::memcpy(dst, e.acc, sizeof(e.acc));
    #endif
    }
    
    void FinnyTable::reset(){
    for(auto& persp : e)
        for(auto& bucket : persp)
            for(auto& entry : bucket){
                std::memcpy(entry.acc, net.ftBias, sizeof(entry.acc));
                std::memset(entry.pieces, 0, sizeof(entry.pieces));
            }
    }


    bool load(const std::string& path) {
        std::ifstream f(path, std::ios::binary);
        if(!f) return false;

        f.read(reinterpret_cast<char*>(net.ftWeights), sizeof(net.ftWeights));
        f.read(reinterpret_cast<char*>(net.ftBias), sizeof(net.ftBias));
        f.read(reinterpret_cast<char*>(net.outWeights), sizeof(net.outWeights));
        f.read(reinterpret_cast<char*>(net.outBias), sizeof(net.outBias));
        return static_cast<bool>(f);
    }

#if defined(__APPLE__)
    // Apple clang's #embed rejects nets whose first bytes look like a UTF-16 BOM.
    // Path is relative to the directory the compiler runs in (the repo root).
    extern "C" const unsigned char NET_BEGIN[] __asm__("_net_begin");
    extern "C" const unsigned char NET_END[] __asm__("_net_end");
    __asm__(".section __TEXT,__const\n"
            ".p2align 6\n"
            "_net_begin:\n"
            ".incbin \"nets/net1024_kb4_wdl40_1616m.bin\"\n"
            "_net_end:\n"
            ".text\n");
#else
    namespace {
    #if defined(__INTELLISENSE__)
    alignas(64) const unsigned char EMBEDDED[1] = {};
    #else
    alignas(64) const unsigned char EMBEDDED[] = {
        #embed "../nets/net1024_kb4_wdl40_1616m.bin"
    };
    #endif
    }
#endif

void loadEmbedded() {
    constexpr size_t used = sizeof(net.ftWeights) + sizeof(net.ftBias)
                          + sizeof(net.outWeights) + sizeof(net.outBias);
#if defined(__APPLE__)
    if(static_cast<size_t>(NET_END - NET_BEGIN) != (used + 63) / 64 * 64){
        std::cerr << "network file does not match H\n";
        std::exit(1);
    }
    const unsigned char* p = NET_BEGIN;
#else
#if !defined(__INTELLISENSE__)
    static_assert(sizeof(EMBEDDED) == (used + 63) / 64 * 64, "network file does not match H");
#endif
    const unsigned char* p = EMBEDDED;
#endif
    auto read = [&](void* dst, size_t n){ std::memcpy(dst, p, n); p += n; };
    read(net.ftWeights, sizeof(net.ftWeights));
    read(net.ftBias, sizeof(net.ftBias));
    read(net.outWeights, sizeof(net.outWeights));
    read(net.outBias, sizeof(net.outBias));
}
int outputBucket(const Board& board){
    int pieces = popcount(board.occupied());
    return (pieces - 2) / 4;
}
}
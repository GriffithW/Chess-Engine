#include "nnue.h"
#include <algorithm>
#include <fstream>
#include <random>
#include <cstring>
namespace nnue {
    Network net;
    namespace {
        int pIdx(int color) {return color == WHITE ? 0 : 1;} 
    }

    int featureIndex(int perspective, int color, int type, int sq){
        if(perspective == WHITE){
            sq ^= 56;
        }
        int rel = (color == perspective) ? 0 : 1;
        return rel * 384 + type * 64 + sq;
    }

    void add(Accumulator& acc, int color, int type, int sq){
        for(int p : {WHITE, BLACK}) {
            const int16_t* row = net.ftWeights[featureIndex(p, color,  type, sq)];
            int16_t* a = acc.v[pIdx(p)];
            for(int i = 0; i < H; i++) a[i] += row[i];
        }
    }

    void sub(Accumulator& acc, int color, int type, int sq){
        for(int p : {WHITE, BLACK}) {
            const int16_t* row = net.ftWeights[featureIndex(p, color,  type, sq)];
            int16_t* a = acc.v[pIdx(p)];
            for(int i = 0; i < H; i++) a[i] -= row[i];
        }
    }

    int evaluate(const Accumulator& acc, int sideToMove){
        const int16_t* us = acc.v[pIdx(sideToMove)];
        const int16_t* them = acc.v[pIdx(sideToMove == WHITE ? BLACK : WHITE)];

        int32_t sum = 0;

        for(int i = 0; i < H; i++){
            int32_t u = std::clamp<int32_t>(us[i], 0, QA);
            int32_t t = std::clamp<int32_t>(them[i], 0, QA);
            sum += u * u * net.outWeights[i];
            sum += t * t * net.outWeights[H + i];
        }
        sum /= QA;
        sum += net.outBias;
        return sum * SCALE / (QA * QB);
    }

    void initRandom(uint32_t seed){
        std::mt19937 rng(seed);
        std::uniform_int_distribution<int> small(-20, 20);
        for(auto& row : net.ftWeights) for (auto& w : row) w = static_cast<uint16_t>(small(rng));
        for(auto& b : net.ftBias) b = static_cast<uint16_t>(small(rng));
        for(auto& w : net.outWeights) w = static_cast<uint16_t>(small(rng));

        net.outBias = 0;
    }

    bool load(const std::string& path) {
        std::ifstream f(path, std::ios::binary);
        if(!f) return false;

        f.read(reinterpret_cast<char*>(net.ftWeights), sizeof(net.ftWeights));
        f.read(reinterpret_cast<char*>(net.ftBias), sizeof(net.ftBias));
        f.read(reinterpret_cast<char*>(net.outWeights), sizeof(net.outWeights));
        f.read(reinterpret_cast<char*>(&net.outBias), sizeof(net.outBias));
        return static_cast<bool>(f);
    }

    namespace {
    alignas(64) const unsigned char EMBEDDED[] = {
        #embed "../nets/net.bin"
    };
    }

void loadEmbedded() {
    constexpr size_t used = sizeof(net.ftWeights) + sizeof(net.ftBias)
                          + sizeof(net.outWeights) + sizeof(net.outBias);
    static_assert(sizeof(EMBEDDED) == (used + 63) / 64 * 64, "network file does not match H");

    const unsigned char* p = EMBEDDED;
    auto read = [&](void* dst, size_t n){ std::memcpy(dst, p, n); p += n; };
    read(net.ftWeights, sizeof(net.ftWeights));
    read(net.ftBias, sizeof(net.ftBias));
    read(net.outWeights, sizeof(net.outWeights));
    read(&net.outBias, sizeof(net.outBias));
}
}
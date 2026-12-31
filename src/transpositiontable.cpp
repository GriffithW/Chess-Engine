#include "transpositiontable.h"
#include <bit>
#include <algorithm>
#include <cstring>
#include <thread>
#include <new>
#include <climits>

static constexpr std::align_val_t TT_ALIGN{64};

TranspositionTable::~TranspositionTable(){
    ::operator delete(table, TT_ALIGN);
}
namespace ttLayout{
    constexpr int TO_SHIFT = 0, FROM_SHIFT = 6, FLAG_PROMO_SHIFT = 12;
    constexpr int SCORE_SHIFT = 16, EVAL_SHIFT = 32, DEPTH_SHIFT = 48;
    constexpr int BOUND_SHIFT = 56, AGE_SHIFT = 58, PV_SHIFT = 63;
    constexpr int DEPTH_OFFSET = 8;
    static_assert(ttLayout::PV_SHIFT + 1 <= 64);
};

void TranspositionTable::resize(int mb){
    size_t bytes = static_cast<size_t>(mb) * 1024 * 1024;
    size_t n = std::bit_floor(bytes / sizeof(TTCluster));
    if(n != count){
        ::operator delete(table, TT_ALIGN);
        table = nullptr;
        table = static_cast<TTCluster*>(::operator new(n * sizeof(TTCluster), TT_ALIGN));
        count = n;
    }
    clear();
}

static uint16_t encodeMove(const Move& m) {
    uint16_t code;
    bool cap = m.flag & CAPTURE;
    if (m.flag & PROMOTION)       code = 8 | (cap ? 4 : 0) | (m.promotion - KNIGHT);   
    else if (m.flag & EN_PASSANT) code = 5;
    else if (m.flag & CASTLE)     code = (m.to % 8 > m.from % 8) ? 2 : 3;              
    else if (m.flag & DOUBLE_PUSH) code = 1;
    else                          code = cap ? 4 : 0;
    return uint16_t(m.from | (m.to << 6) | (code << 12));
}

static Move decodeMove(uint16_t raw) {
    Move m{};
    if (raw == 0) return m;                       
    m.from = raw & 63;
    m.to   = (raw >> 6) & 63;
    int code = raw >> 12;

    if (code & 8) {
        m.flag = PROMOTION | ((code & 4) ? CAPTURE : 0);
        m.promotion = KNIGHT + (code & 3);
    } else switch (code) {
        case 1: m.flag = DOUBLE_PUSH; break;
        case 2: case 3: m.flag = CASTLE; break;
        case 4: m.flag = CAPTURE; break;
        case 5: m.flag = CAPTURE | EN_PASSANT; break;
        default: m.flag = 0;                       
    }
    return m;
}

    static uint64_t packData(const TTEntry& e, uint8_t age){
    return  uint64_t(encodeMove(e.best))
         | (int64_t(uint16_t(int16_t(e.score)))            << ttLayout::SCORE_SHIFT)
         | (int64_t(uint16_t(int16_t(std::max(e.eval, INT16_MIN))))             << ttLayout::EVAL_SHIFT)
         | (uint64_t(uint8_t(e.depth + ttLayout::DEPTH_OFFSET)) << ttLayout::DEPTH_SHIFT)
         | (uint64_t((e.bound) & 3)                             << ttLayout::BOUND_SHIFT)
         | (uint64_t(age & 31)                                  << ttLayout::AGE_SHIFT)
         | (uint64_t(e.pvNode) & 1)                             << ttLayout::PV_SHIFT;
}

static TTEntry unpackData(uint64_t key, uint64_t d){
    Move m = decodeMove(uint16_t(d));
    
    int score   = int16_t((d >> ttLayout::SCORE_SHIFT) & 0xFFFF);
    int eval   = int16_t((d >> ttLayout::EVAL_SHIFT) & 0xFFFF);
    eval = eval == INT16_MIN ? NO_EVAL : eval;
    int depth   = int((d >> ttLayout::DEPTH_SHIFT) & 0xFF) - ttLayout::DEPTH_OFFSET;
    Bound bound = Bound((d >> ttLayout::BOUND_SHIFT) & 3);
    bool pvNode = bool((d >> ttLayout::PV_SHIFT) & 1);
    return {key, m, score, eval, depth, bound, pvNode};
}

static int depthOf(uint64_t d){ return int((d >> ttLayout::DEPTH_SHIFT) & 0xFF) - ttLayout::DEPTH_OFFSET; }
static uint8_t ageOf(uint64_t d) { return (d >> ttLayout::AGE_SHIFT) & 31; }
static Bound boundOf(uint64_t d) { return Bound((d >> ttLayout::BOUND_SHIFT) & 3); }


static inline uint16_t keyOf(uint64_t hash) { return uint16_t (hash >> 48);}


void TranspositionTable::push(TTEntry entry, uint64_t hash) {
    TTCluster& c = cluster(hash);
    const uint16_t k = keyOf(hash);

    auto worth = [&](uint64_t d){
        int relAge = (age - ageOf(d)) & 31;
        return depthOf(d) - 8 * relAge;
    };

    int target = -1;
    for(int i = 0; i < TT_WAYS; ++i){
        uint64_t oldData = c.data[i].load(std::memory_order_relaxed);
        
        if (oldData != 0 && c.key[i].load(std::memory_order_relaxed) == k){
            TTEntry old = unpackData(hash, oldData);
            if(!(entry.depth >= old.depth - 3 || entry.bound == EXACT)){
                if(ageOf(oldData) != age){
                    constexpr uint64_t AGE_MASK = uint64_t(31) << ttLayout::AGE_SHIFT;
                    uint64_t refreshed = (oldData & ~AGE_MASK) | (uint64_t(age) << ttLayout::AGE_SHIFT);
                    c.data[i].store(refreshed, std::memory_order_relaxed);
                }
                return;
            }

            if(entry.best == Move{}) entry.best = old.best;
            if(entry.eval == NO_EVAL) entry.eval = old.eval;
            target = i;
            break;
        }
    }

    if(target < 0){
        int best = INT_MAX;
        for(int i = 0; i < TT_WAYS; ++i){
            uint64_t d = c.data[i].load(std::memory_order_relaxed);
            if(d == 0) {target = i; break; }
            int w = worth(d);
            if(w < best) { best = w; target = i; }
        }
    }
    
    c.key[target].store(k, std::memory_order_relaxed);
    c.data[target].store(packData(entry, age), std::memory_order_relaxed);
}

TTProbe TranspositionTable::probeTT(uint64_t hash, int ply) const{
    const TTCluster& c = cluster(hash);    
    const  uint16_t k = keyOf(hash);
    for(int i = 0; i < TT_WAYS; ++i){ 
        if(c.key[i].load(std::memory_order_relaxed) != k) continue;
        uint64_t data = c.data[i].load(std::memory_order_relaxed);
        if(data == 0) continue;
        const auto e = unpackData(hash, data);
        if(e.bound == NONE) return {false, Move{}, NO_SCORE, e.eval, NO_DEPTH, NONE, e.pvNode};
        return {true, e.best, scoreFromTT(e.score, ply), e.eval, e.depth, e.bound, e.pvNode};       
    }
    return {};
}

    void TranspositionTable::clear(){
        size_t bytes = count * sizeof(TTCluster);
        unsigned threads = bytes < (64ull << 20) ? 1
                        : std::max(1u, std::thread::hardware_concurrency());
        size_t chunk = (count + threads - 1) / threads;
        std::vector<std::thread> workers;
        for(unsigned t = 0; t < threads; ++t){
            size_t start = t * chunk;
            size_t end = std::min(count, start + chunk);
            if(start >= end) break;
            workers.emplace_back([this, start, end]{
                std::memset(static_cast<void*>(table + start), 0, (end - start) * sizeof(TTCluster));
            });
        }
        for(auto& w : workers) w.join();
    }

    int TranspositionTable::hashfull() const {
        int used = 0;
        for(uint64_t c = 0; c < 334 && c < count; c++){
            for(int i = 0; i < TT_WAYS; ++i){
                uint64_t d = table[c].data[i].load(std::memory_order_relaxed);
                if(d != 0 && ageOf(d) == age)
                    used++;
            }
        }
        return std::min(used, 1000);
    }
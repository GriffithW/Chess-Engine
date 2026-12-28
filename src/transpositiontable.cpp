#include "transpositiontable.h"
#include <bit>
#include <algorithm>
#include <cstring>
#include <thread>
#include <new>

static constexpr std::align_val_t TT_ALIGN{64};

TranspositionTable::~TranspositionTable(){
    ::operator delete(table, TT_ALIGN);
}
namespace ttLayout{
    constexpr int TO_SHIFT = 0, FROM_SHIFT = 6, FLAG_PROMO_SHIFT = 12;
    constexpr int SCORE_SHIFT = 16, EVAL_SHIFT = 32, DEPTH_SHIFT = 48;
    constexpr int BOUND_SHIFT = 56, AGE_SHIFT = 58;
    constexpr int DEPTH_OFFSET = 8;
    static_assert(ttLayout::AGE_SHIFT + 6 <= 64);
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
         | (uint64_t(age & 63)                                  << ttLayout::AGE_SHIFT);
}

static TTEntry unpackData(uint64_t key, uint64_t d){
    Move m = decodeMove(uint16_t(d));
    
    int score   = int16_t((d >> ttLayout::SCORE_SHIFT) & 0xFFFF);
    int eval   = int16_t((d >> ttLayout::EVAL_SHIFT) & 0xFFFF);
    eval = eval == INT16_MIN ? NO_EVAL : eval;
    int depth   = int((d >> ttLayout::DEPTH_SHIFT) & 0xFF) - ttLayout::DEPTH_OFFSET;
    Bound bound = Bound((d >> ttLayout::BOUND_SHIFT) & 3);
    return {key, m, score, eval, depth, bound};
}

static int depthOf(uint64_t d){ return int((d >> ttLayout::DEPTH_SHIFT) & 0xFF) - ttLayout::DEPTH_OFFSET; }
static uint8_t ageOf(uint64_t d) { return (d >> ttLayout::AGE_SHIFT) & 63; }
static Bound boundOf(uint64_t d) { return Bound((d >> ttLayout::BOUND_SHIFT) & 3); }



void TranspositionTable::push(TTEntry entry, uint64_t hash) {
    TTCluster& c = cluster(hash);
    
    auto worth = [&](uint64_t d){
        int relAge = (age - ageOf(d)) & 63;
        return depthOf(d) - 8 * relAge;
    };
    TTData* target = nullptr;
    for(auto& d : c.entries){
        uint64_t oldData = d.data.load(std::memory_order_relaxed);
        uint64_t oldKey = d.key.load(std::memory_order_relaxed) ^ oldData;
        
        if (oldKey == hash ){
            TTEntry old = unpackData(oldKey, oldData);
            if(!(entry.depth >= old.depth - 3 || entry.bound == EXACT))
                return;

            if(entry.best == Move{}) entry.best = old.best;
            if(entry.eval == NO_EVAL) entry.eval = old.eval;
            target = &d;
            break;
        }
    }

    if(!target){
        uint64_t d0 = c.entries[0].data.load(std::memory_order_relaxed);
        uint64_t d1 = c.entries[1].data.load(std::memory_order_relaxed);
        target = worth(d0) <= worth(d1) ? &c.entries[0] : &c.entries[1];
    }
    uint64_t data = packData(entry, age);
    target->key.store(hash ^ data, std::memory_order_relaxed);
    target->data.store(data, std::memory_order_relaxed);
}

TTProbe TranspositionTable::probeTT(uint64_t hash, int ply) const{
    const TTCluster& c = cluster(hash);    
    for(const TTData& s : c.entries){ 
        uint64_t data = s.data.load(std::memory_order_relaxed);
        uint64_t key = s.key.load(std::memory_order_relaxed);
        if(hash == (key ^ data)){ 
            const auto& e = unpackData(key ^ data, data);
            if(e.bound == NONE) return {false, Move{}, NO_SCORE, e.eval, NO_DEPTH, NONE};
            return {true, e.best, scoreFromTT(e.score, ply), e.eval, e.depth, e.bound};
        }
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
        for(uint64_t c = 0; c < 500 && c < count; c++){
            for(const TTData& e : table[c].entries){
                uint64_t d = e.data.load(std::memory_order_relaxed);
                if(d != 0 && ageOf(d) == age)
                    used++;
            }
        }
        return used;
    }
#include "transpositiontable.h"
#include <bit>
#include <algorithm>
#include <cstring>

void TranspositionTable::resize(int mb){
    size_t bytes = static_cast<size_t>(mb) * 1024 * 1024;
    size_t entries = std::bit_floor(bytes / sizeof(TTData{}));
    table = std::vector<TTData>(entries);
}
    static uint64_t packData(const TTEntry& e){
    uint64_t score = std::clamp(e.score + 16777216, 0, 33554431);
    return  uint64_t(e.best.to)
         | (uint64_t(e.best.from)      << 6)
         | (uint64_t(e.best.flag)      << 12)
         | (uint64_t(e.best.promotion) << 17)
         | (score                      << 20)
         | (uint64_t(e.bound)          << 45)
         | (uint64_t(e.depth)          << 47);
}

static TTEntry unpackData(uint64_t key, uint64_t d){
    Move m;
    m.to        = d & 63;
    m.from      = (d >> 6) & 63;
    m.flag      = (d >> 12) & 31;
    m.promotion = (d >> 17) & 7;
    int score   = int((d >> 20) & 0x1FFFFFF) - 16777216;
    Bound bound = static_cast<Bound>((d >> 45) & 3);
    int depth   = (d >> 47) & 255;
    return {key, m, score, depth, bound};
}


void TranspositionTable::push(TTEntry entry, uint64_t hash) {
    TTData& s = table[hash & (table.size() - 1)];
    
    uint64_t oldData = s.data.load(std::memory_order_relaxed);
    uint64_t oldKey = s.key.load(std::memory_order_relaxed) ^ oldData;
    TTEntry old = unpackData(oldKey, oldData);

    if (old.key != hash || entry.depth >= old.depth - 3 || entry.bound == EXACT){
        uint64_t data = packData(entry);
        s.key.store(hash ^ data, std::memory_order_relaxed);
        s.data.store(data, std::memory_order_relaxed);
    }
    }

TTProbe TranspositionTable::probeTT(uint64_t hash, int ply) const{
        const TTData& s = slot(hash);
        uint64_t data = s.data.load(std::memory_order_relaxed);
        uint64_t key = s.key.load(std::memory_order_relaxed) ^ data;
        if(hash != key) return {};
        const auto& e = unpackData(key, data);
        return {true, e.best, scoreFromTT(e.score, ply), e.depth, e.bound};
    }

    void TranspositionTable::clear(){
        for(TTData& d : table){
            d.key.store(0, std::memory_order_relaxed);
            d.data.store(0, std::memory_order_relaxed);
        }
    }
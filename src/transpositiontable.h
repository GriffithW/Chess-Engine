#pragma once
#include "bitboard.h"



constexpr int TT_WAYS = 3;

struct alignas(32) TTCluster {
    std::atomic<uint64_t> data[TT_WAYS];
    std::atomic<uint16_t> key[TT_WAYS];
    uint16_t pad;
};
static_assert(sizeof(TTCluster) == 32);

class TranspositionTable{
        TTCluster* table = nullptr;
        size_t count = 0;
    public:
        TranspositionTable() = default;
        ~TranspositionTable();
        TranspositionTable(const TranspositionTable&) = delete;
        TranspositionTable& operator=(const TranspositionTable&) = delete;

        void prefetch(uint64_t hash) const {
            __builtin_prefetch(&table[hash & (count - 1)]);
        }
        void resize(int mb);

        void push(TTEntry entry, uint64_t hash);
        bool empty() const {return count == 0;}
        void clear();
        void newSearch(){age = (age + 1) & 63;}
        TTProbe probeTT(uint64_t, int ply) const;
        int hashfull() const;
    private:
        const TTCluster& cluster(uint64_t hash) const {return table[hash & (count - 1)]; };
        TTCluster& cluster(uint64_t hash) {return table[hash & (count - 1)]; }
        
        uint8_t age = 0;
        
};
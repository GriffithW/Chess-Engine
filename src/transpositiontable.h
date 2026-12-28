#pragma once
#include "bitboard.h"

struct alignas(32) TTCluster {
    TTData entries[2];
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
        // const TTData& slot(uint64_t hash) const 
        uint8_t age = 0;
        
};
#pragma once
#include "bitboard.h"

struct alignas(32) TTCluster {
    TTData entries[2];
};
static_assert(sizeof(TTCluster) == 32);

class TranspositionTable{
        std::vector<TTCluster> table;
    public:

        void prefetch(uint64_t hash) const {
            __builtin_prefetch(&table[hash & (table.size() - 1)]);
        }
        void resize(int mb);

        void push(TTEntry entry, uint64_t hash);
        bool empty() const {return table.empty();}
        void clear();
        void newSearch(){age = (age + 1) & 63;}
        TTProbe probeTT(uint64_t, int ply) const;
        int hashfull() const;
    private:
        const TTCluster& cluster(uint64_t hash) const {return table[hash & (table.size() - 1)]; };
        TTCluster& cluster(uint64_t hash) {return table[hash & (table.size() - 1)]; }
        // const TTData& slot(uint64_t hash) const 
        uint8_t age = 0;
        
};
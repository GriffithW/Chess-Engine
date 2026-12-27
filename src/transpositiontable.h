#pragma once
#include "bitboard.h"

class TranspositionTable{
    public:

        void prefetch(uint64_t hash) const {
            __builtin_prefetch(&table[hash & (table.size() - 1)]);
        }
        void resize(int mb);

        void push(TTEntry entry, uint64_t hash);
        bool empty() const {return table.empty();}
        void clear();
        
        TTProbe probeTT(uint64_t, int ply) const;
    private:
        const TTData& slot(uint64_t hash) const {return table[hash & (table.size() - 1)]; }
        
        std::vector<TTData> table;
        
};
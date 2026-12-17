#pragma once
#include "bitboard.h"

class TranspositionTable{
    public:
            struct TTEntry {
                uint64_t key;
                Move best;
                int score;
                int depth;
                Bound bound;
            };

        TTEntry& slot(uint64_t hash) {return table[hash & (table.size() - 1)]; }

        void resize(int mb);

        void push(TTEntry entry, uint64_t hash);
        

    private:
        
        std::vector<TTEntry> table;
    
};
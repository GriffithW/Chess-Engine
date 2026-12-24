#include "transpositiontable.h"
#include <bit>


void TranspositionTable::resize(int mb){
    size_t bytes = static_cast<size_t>(mb) * 1024 * 1024;
    size_t entries = std::bit_floor(bytes / sizeof(TTEntry));
    table.assign(entries, TTEntry{});
}

void TranspositionTable::push(TTEntry entry, uint64_t hash) {
    TTEntry& old = table[hash & (table.size() - 1)];
    if (old.key != hash || entry.depth >= old.depth - 3 || entry.bound == EXACT)
        old = entry;
}
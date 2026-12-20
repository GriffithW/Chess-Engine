#pragma once
namespace feat {
    constexpr int MATERIAL = 0;
    constexpr int PST = MATERIAL + 6;
    constexpr int PASSED = PST + 6 * 64;
    constexpr int SHIELD = PASSED + 8;
    constexpr int OPENFILE = SHIELD + 2; 
    constexpr int OPENROOKFILE = OPENFILE + 2;
    constexpr int MOB_OFFSET[6] = {0, 0, 9, 23, 38, 0};
    constexpr int MOBILITY = OPENROOKFILE + 2;
    constexpr int KA_MAX = 30;
    constexpr int KING_ATTACK = MOBILITY + 66;
    constexpr int BISHOP_PAIR = KING_ATTACK + KA_MAX + 1; //+1 for 30 or more
    constexpr int TEMPO = BISHOP_PAIR + 1;
    constexpr int COUNT = TEMPO + 1;
 }
#pragma once
namespace feat {
    constexpr int MATERIAL = 0;
    constexpr int PST = MATERIAL + 6;
    constexpr int PASSED = PST + 6 * 64;
    constexpr int SHIELD = PASSED + 8;
    constexpr int OPENFILE = SHIELD + 2; 
    constexpr int COUNT = OPENFILE + 2;
 }
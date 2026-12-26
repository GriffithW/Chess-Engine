#include "timemanager.h"

void TimeManager::setLimits(SearchLimits& l){
    limits = l;
    start = std::chrono::steady_clock::now();
    softLimit = limits.softMs / 2.0;
}

bool TimeManager::shouldStop(){
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    if(limits.softMs > 0 && elapsed > softLimit) return true;
    return false;
}

bool TimeManager::hardLimitReached(){
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
    if(limits.hardMs > 0 && elapsed > limits.hardMs) return true;
    return false;
}
#include "timemanager.h"

void TimeManager::setLimits(SearchLimits& l){
    limits = l;
    restart();
    softLimit = limits.softMs / 2.0;
}

bool TimeManager::shouldStop(){
    if(limits.softMs > 0 && elapsedMs() > softLimit) return true;
    return false;
}

bool TimeManager::hardLimitReached(){
    if(limits.hardMs > 0 && elapsedMs() > limits.hardMs) return true;
    return false;
}


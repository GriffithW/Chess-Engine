#pragma once
#include "bitboard.h"

class TimeManager {
    public:
        TimeManager(SearchLimits& l) : limits(l) {}
        void setLimits(SearchLimits& l);
        bool shouldStop();
        bool hardLimitReached();
        void updateSoftLimit(double sl) { softLimit = sl;};
        static int64_t nowMs(){return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count(); }
        void restart(){ startMs = nowMs(); }
        int64_t elapsedMs() const { return nowMs() - startMs; }
    private:
        
        double softLimit = 0;
        SearchLimits& limits;
        std::atomic<int64_t> startMs;
};
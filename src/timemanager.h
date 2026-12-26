#pragma once
#include "bitboard.h"

class TimeManager {
    public:
        TimeManager(SearchLimits& l) : limits(l) {}
        void setLimits(SearchLimits& l);
        bool shouldStop();
        bool hardLimitReached();
        void updateSoftLimit(double sl) { softLimit = sl;};
        int64_t elapsedMs() const {
            return std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start).count();
        }
    private:
        double softLimit = 0;
        SearchLimits& limits;
        std::chrono::steady_clock::time_point start;
};
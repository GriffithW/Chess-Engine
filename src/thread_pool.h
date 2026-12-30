#pragma once
#include "bitboard.h"
#include <pthread.h>
#include <mutex>
#include <condition_variable>
#include "board.h"
#include "search.h"

class ThreadPool {

    public:
        void resize(int n, SharedState& shared);
        void startSearch(const Board& root, SearchLimits& limits, bool ponder);
        void stopSearch(){shared->stop = true;}
        void waitForSearch();
        void clear();
        void ponderhit();
        SearchResult result() {waitForSearch(); return res;}
        ~ThreadPool(){shutdown();}

    private:
        void workerLoop(int id);
        void shutdown();
        SearchResult pickBest();

        std::vector<SearchResult> results;
        std::vector<std::unique_ptr<Searcher>> searchers;
        std::vector<pthread_t> threads;
        SharedState* shared;
        SearchResult res;
        std::mutex mtx;
        std::condition_variable cv;
        std::condition_variable cvDone;
        uint64_t generation = 0;
        int running = 0;
        bool quitting = false;
};
#include "bitboard.h"
#include <thread>
#include <mutex>
#include <condition_variable>
#include "board.h"
#include "search.h"
struct SharedState {
    SearchLimits limits;
    std::atomic<bool> stop{false};
    TranspositionTable table;
};
class ThreadPool {

    public:
        void resize(int n, SharedState& shared);
        void startSearch(const Board& root);
        void stopSearch(){shared->stop = true;}
        void waitForSearch();
        void clear();
        ~ThreadPool(){shutdown();}

    private:
        void workerLoop(int id);
        void shutdown();

        std::vector<std::unique_ptr<Searcher>> searchers;
        std::vector<std::thread> threads;
        SharedState* shared;

        std::mutex mtx;
        std::condition_variable cv;
        std::condition_variable cvDone;
        uint64_t generation = 0;
        int running = 0;
        bool quitting = false;
};
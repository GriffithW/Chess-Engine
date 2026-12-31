#include "thread_pool.h"
#include <climits>


void ThreadPool::workerLoop(int id){
    uint64_t seen = 0;
    while(true){

        {
            std::unique_lock lock(mtx);
            cv.wait(lock, [&] {return quitting || generation != seen;});
            if (quitting) return;
            seen = generation;
        }
        
        SearchResult r = searchers[id]->start();
        results[id] = r;

        if(id == 0){
            shared->stop = true;
            {
                // wait until every helper thread has written its result
                std::unique_lock lock(mtx);
                cvDone.wait(lock, [&]{ return running == 1; });
            }
            res = pickBest();
            res.nodes = shared->totalNodes();
            if(!shared->limits.silent){
                std::cout << "bestmove " << moveToString(res.best);
                if(res.ponder != Move{}) std::cout << " ponder " << moveToString(res.ponder);
                std::cout << std::endl;
            }
        }
        {
            std::lock_guard lock(mtx);
            --running;
        }
        cvDone.notify_all();

    }
}

SearchResult ThreadPool::pickBest(){
    int n = (int)results.size();
    if(n == 1 || results[0].depth == 0) return results[0];

    int minScore = INT_MAX;
    for(auto& r : results) if(r.depth > 0) minScore = std::min(minScore, r.score);

    auto weight = [&](const SearchResult& r){
        return int64_t(r.score - minScore + 14) * r.depth;
    };

    auto votesFor = [&](Move m){
        int64_t v = 0;
        for(auto& r : results) if(r.depth > 0 && r.best == m) v += weight(r);
        return v;
    };

    int bestIdx = 0;
    for(int i = 1; i < n; i++){
        const auto& r = results[i];
        const auto& b = results[bestIdx];
        if(r.depth == 0) continue;

        if(r.score >= MATE - MAX_PLY || b.score >= MATE - MAX_PLY){
            if(r.score > b.score) bestIdx = i;
            continue;
        }
        if(votesFor(r.best) > votesFor(b.best))
            bestIdx = i;
    }

    return results[bestIdx];
}

void ThreadPool::startSearch(const Board& root, SearchLimits& limits, bool ponder){
    waitForSearch();
    shared->limits = limits;
    shared->stop = false;
    shared->pondering = ponder;
    shared->table.newSearch();
    for (auto& s : searchers) s->setPosition(root);
    {
        std::lock_guard lock(mtx);
        running = (int)searchers.size();
        generation++;
    }
    cv.notify_all();
}

void ThreadPool::waitForSearch(){
    std::unique_lock lock(mtx);
    cvDone.wait(lock, [&] { return running == 0; });
}
void ThreadPool::resize(int n, SharedState& s){
    shutdown();
    shared = &s;
    quitting = false;
    generation = 0;
    running = 0;
    searchers.clear();
    results.assign(n, {});
    s.nodes = std::vector<NodeCounter>(n);
    for(int i = 0; i < n; i++){
        searchers.push_back(std::make_unique<Searcher>(i, s));
    }
    struct Arg { ThreadPool* pool; int id; };
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 8 * 1024 * 1024);
    for(int i = 0; i < n; i++){
        pthread_t t;
        auto entry = [](void* p) -> void*{
            std::unique_ptr<Arg> a(static_cast<Arg*>(p));
            a->pool->workerLoop(a->id);
            return nullptr;
        };
        if(pthread_create(&t, &attr, entry, new Arg{this, i}) != 0)
            std::abort();
        threads.push_back(t);
    }
}
void ThreadPool::clear(){
    for(auto& s : searchers){
        s->clearHist();
    }
}
void ThreadPool::shutdown(){
    if(threads.empty()) return;
    stopSearch();
    waitForSearch();
    {
        std::lock_guard lock(mtx);
        quitting = true;
    }
    cv.notify_all();
    for (auto& t : threads) pthread_join(t, nullptr);
    threads.clear();
}

void ThreadPool::ponderhit(){
    //searchers[0]->restartClock();
    shared->pondering = false;
}
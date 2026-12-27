#include "thread_pool.h"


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

        if(id == 0){
            shared->stop = true;
            res = r;
        }
        {
            std::lock_guard lock(mtx);
            if(--running == 0) cvDone.notify_all();
        }

    }
}

void ThreadPool::startSearch(const Board& root, SearchLimits& limits){
    waitForSearch();
    shared->limits = limits;
    shared->stop = false;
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
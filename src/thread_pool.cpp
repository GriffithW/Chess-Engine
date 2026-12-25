// #include "thread_pool.h"


// void ThreadPool::workerLoop(int id){
//     uint64_t seen = 0;
//     while(true){

//         {
//             std::unique_lock lock(mtx);
//             cv.wait(lock, [&] {return quitting || generation != seen;});
//             if (quitting) return;
//             seen = generation;
//         }
        
//         searchers[id].start();

//         if(id == 0) shared->stop = true;
//         {
//             std::lock_guard lock(mtx);
//             if(--running == 0) cvDone.notify_all();
//         }

//     }
// }

// void ThreadPool::startSearch(const Board& root){
//     waitForSearch();
//     shared->stop = false;
//     {
//         std::lock_guard lock(mtx);
//         running = (int)searchers.size();
//         generation++;
//     }
//     cv.notify_all();
// }

// void ThreadPool::resize(int n, SharedState& s){
//     shutdown();
//     quitting = false;
//     searchers.clear();
//     for(int i = 0; i < n; i++){
//         searchers.push_back(std::make_unique<Searcher>(i, s));
//     }

//     for(int i = 0; i < n; i++){
//         threads.emplace_back(&ThreadPool::workerLoop, this, i);
//     }
// }

// void ThreadPool::shutdown(){

// }
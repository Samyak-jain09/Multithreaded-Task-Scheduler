#pragma once

#include "PriorityQueue.hpp"
#include "TaskGraph.hpp"
#include "Statistics.hpp"
#include <vector>
#include <thread>
#include <atomic>

namespace scheduler {

class WorkerPool {
public:
    WorkerPool(size_t num_threads, PriorityQueue& queue, TaskGraph& graph, Statistics& stats);
    ~WorkerPool();

    void start();
    void shutdown();

private:
    void workerLoop();

    size_t num_threads_;
    PriorityQueue& queue_;
    TaskGraph& graph_;
    Statistics& stats_;

    std::vector<std::thread> workers_;
    std::atomic<bool> shutdown_{false};
};

} // namespace scheduler

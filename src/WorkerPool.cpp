#include "../include/scheduler/WorkerPool.hpp"
#include <iostream>

namespace scheduler {

WorkerPool::WorkerPool(size_t num_threads, PriorityQueue& queue, TaskGraph& graph, Statistics& stats)
    : num_threads_(num_threads), queue_(queue), graph_(graph), stats_(stats) {}

WorkerPool::~WorkerPool() {
    shutdown();
}

void WorkerPool::start() {
    shutdown_.store(false);
    workers_.reserve(num_threads_);
    for (size_t i = 0; i < num_threads_; ++i) {
        workers_.emplace_back(&WorkerPool::workerLoop, this);
    }
}

void WorkerPool::shutdown() {
    bool expected = false;
    if (shutdown_.compare_exchange_strong(expected, true)) {
        // Wake up all workers so they check the shutdown flag
        queue_.notifyAll();

        for (auto& worker : workers_) {
            if (worker.joinable()) {
                worker.join();
            }
        }
        workers_.clear();
    }
}

void WorkerPool::workerLoop() {
    while (true) {
        auto task = queue_.dequeue(shutdown_);
        if (!task) {
            // Queue is empty and shutdown was requested
            break;
        }

        // Try transitioning the task to RUNNING
        if (!graph_.transitionToRunning(task->id)) {
            // Task might have been cancelled/blocked while waiting in the queue
            stats_.recordDequeuedCancelledOrBlocked();
            continue;
        }

        // Record start execution statistics
        stats_.recordRunning();
        task->stats.start_time = std::chrono::steady_clock::now();

        bool success = false;
        try {
            if (task->execute) {
                task->execute();
            }
            success = true;
        } catch (...) {
            success = false;
        }

        auto now = std::chrono::steady_clock::now();
        auto wait_time = std::chrono::duration_cast<std::chrono::microseconds>(task->stats.start_time - task->stats.ready_time);
        auto exec_time = std::chrono::duration_cast<std::chrono::microseconds>(now - task->stats.start_time);

        std::vector<std::shared_ptr<Task>> next_ready;
        std::vector<std::shared_ptr<Task>> blocked;

        if (success) {
            next_ready = graph_.completeTask(task->id, now);
            stats_.recordCompleted(wait_time, exec_time);
        } else {
            blocked = graph_.failTask(task->id, now);
            stats_.recordFailed(wait_time, exec_time);
        }

        // Enqueue tasks that have become READY
        for (const auto& ready_task : next_ready) {
            stats_.recordQueued();
            queue_.enqueue(ready_task);
        }

        // Record stats and cancel promises for tasks that became BLOCKED
        for (const auto& blocked_task : blocked) {
            if (blocked_task->on_cancel) {
                blocked_task->on_cancel("Task blocked due to parent task failure");
            }
            stats_.recordBlocked();
        }
    }
}

} // namespace scheduler

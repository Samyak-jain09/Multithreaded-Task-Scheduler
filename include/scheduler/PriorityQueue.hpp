#pragma once

#include "Task.hpp"
#include <vector>
#include <mutex>
#include <condition_variable>
#include <memory>
#include <chrono>
#include <algorithm>
#include <atomic>

namespace scheduler {

class PriorityQueue {
public:
    explicit PriorityQueue(double aging_factor = 0.1) : aging_factor_(aging_factor) {}

    void enqueue(std::shared_ptr<Task> task) {
        std::lock_guard<std::mutex> lock(mutex_);
        task->stats.ready_time = std::chrono::steady_clock::now();
        task->state = TaskState::READY;
        tasks_.push_back(std::move(task));
        cv_.notify_one();
    }

    // Dequeues the task with the highest effective priority.
    // If block is true, blocks until a task is available or shutdown is requested.
    std::shared_ptr<Task> dequeue(const std::atomic<bool>& shutdown_flag) {
        std::unique_lock<std::mutex> lock(mutex_);
        while (tasks_.empty() && !shutdown_flag.load()) {
            cv_.wait(lock);
        }

        if (shutdown_flag.load() && tasks_.empty()) {
            return nullptr;
        }

        auto it = selectHighestPriorityTask();
        if (it == tasks_.end()) {
            return nullptr;
        }

        auto task = std::move(*it);
        tasks_.erase(it);
        return task;
    }

    bool remove(TaskId id) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = std::find_if(tasks_.begin(), tasks_.end(), [id](const auto& t) {
            return t->id == id;
        });
        if (it != tasks_.end()) {
            tasks_.erase(it);
            return true;
        }
        return false;
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        tasks_.clear();
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return tasks_.size();
    }

    bool empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return tasks_.empty();
    }

    void notifyAll() {
        cv_.notify_all();
    }

    std::mutex& getMutex() {
        return mutex_;
    }

private:
    std::vector<std::shared_ptr<Task>>::iterator selectHighestPriorityTask() {
        if (tasks_.empty()) {
            return tasks_.end();
        }

        auto now = std::chrono::steady_clock::now();
        auto best_it = tasks_.begin();
        double best_priority = calculateEffectivePriority(*best_it, now);

        for (auto it = tasks_.begin() + 1; it != tasks_.end(); ++it) {
            double priority = calculateEffectivePriority(*it, now);
            if (priority > best_priority) {
                best_priority = priority;
                best_it = it;
            } else if (priority == best_priority) {
                // If effective priorities are equal, prefer the one that was ready earlier (FIFO for tie break)
                if ((*it)->stats.ready_time < (*best_it)->stats.ready_time) {
                    best_it = it;
                }
            }
        }
        return best_it;
    }

    double calculateEffectivePriority(const std::shared_ptr<Task>& task, 
                                      std::chrono::steady_clock::time_point now) const {
        double base = static_cast<double>(task->priority);
        if (aging_factor_ <= 0.0) {
            return base;
        }
        auto wait_duration = std::chrono::duration_cast<std::chrono::milliseconds>(now - task->stats.ready_time);
        double wait_seconds = wait_duration.count() / 1000.0;
        return base + (wait_seconds * aging_factor_);
    }

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<std::shared_ptr<Task>> tasks_;
    double aging_factor_;
};

} // namespace scheduler

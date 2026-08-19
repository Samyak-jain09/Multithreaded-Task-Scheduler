#pragma once

#include <chrono>
#include <mutex>
#include <algorithm>

namespace scheduler {

class Statistics {
public:
    Statistics() = default;

    void recordSubmitted() {
        std::lock_guard<std::mutex> lock(mutex_);
        submitted_++;
    }

    void recordCompleted(std::chrono::microseconds wait_time, std::chrono::microseconds exec_time) {
        std::lock_guard<std::mutex> lock(mutex_);
        completed_++;
        currently_running_--;
        
        total_wait_time_ += wait_time;
        total_exec_time_ += exec_time;
        max_exec_time_ = std::max(max_exec_time_, exec_time);
    }

    void recordFailed(std::chrono::microseconds wait_time, std::chrono::microseconds exec_time) {
        std::lock_guard<std::mutex> lock(mutex_);
        failed_++;
        currently_running_--;
        
        total_wait_time_ += wait_time;
        total_exec_time_ += exec_time;
        max_exec_time_ = std::max(max_exec_time_, exec_time);
    }

    void recordCancelled() {
        std::lock_guard<std::mutex> lock(mutex_);
        cancelled_++;
    }

    void recordBlocked() {
        std::lock_guard<std::mutex> lock(mutex_);
        blocked_++;
    }

    void recordRunning() {
        std::lock_guard<std::mutex> lock(mutex_);
        currently_running_++;
        currently_queued_--;
        peak_concurrent_tasks_ = std::max(peak_concurrent_tasks_, currently_running_);
    }

    void recordQueued() {
        std::lock_guard<std::mutex> lock(mutex_);
        currently_queued_++;
    }

    void recordDequeuedCancelledOrBlocked() {
        std::lock_guard<std::mutex> lock(mutex_);
        currently_queued_--;
    }

    // Getters for statistics
    uint64_t getSubmitted() const { std::lock_guard<std::mutex> lock(mutex_); return submitted_; }
    uint64_t getCompleted() const { std::lock_guard<std::mutex> lock(mutex_); return completed_; }
    uint64_t getFailed() const { std::lock_guard<std::mutex> lock(mutex_); return failed_; }
    uint64_t getCancelled() const { std::lock_guard<std::mutex> lock(mutex_); return cancelled_; }
    uint64_t getBlocked() const { std::lock_guard<std::mutex> lock(mutex_); return blocked_; }
    uint64_t getCurrentlyRunning() const { std::lock_guard<std::mutex> lock(mutex_); return currently_running_; }
    uint64_t getCurrentlyQueued() const { std::lock_guard<std::mutex> lock(mutex_); return currently_queued_; }
    uint64_t getPeakConcurrentTasks() const { std::lock_guard<std::mutex> lock(mutex_); return peak_concurrent_tasks_; }

    double getAverageQueueWaitTimeMs() const {
        std::lock_guard<std::mutex> lock(mutex_);
        uint64_t finished = completed_ + failed_;
        if (finished == 0) return 0.0;
        return std::chrono::duration<double, std::milli>(total_wait_time_).count() / finished;
    }

    double getAverageExecutionTimeMs() const {
        std::lock_guard<std::mutex> lock(mutex_);
        uint64_t finished = completed_ + failed_;
        if (finished == 0) return 0.0;
        return std::chrono::duration<double, std::milli>(total_exec_time_).count() / finished;
    }

    double getMaxExecutionTimeMs() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return std::chrono::duration<double, std::milli>(max_exec_time_).count();
    }

private:
    mutable std::mutex mutex_;
    uint64_t submitted_{0};
    uint64_t completed_{0};
    uint64_t failed_{0};
    uint64_t cancelled_{0};
    uint64_t blocked_{0};
    uint64_t currently_running_{0};
    uint64_t currently_queued_{0};
    uint64_t peak_concurrent_tasks_{0};

    std::chrono::microseconds total_wait_time_{0};
    std::chrono::microseconds total_exec_time_{0};
    std::chrono::microseconds max_exec_time_{0};
};

} // namespace scheduler

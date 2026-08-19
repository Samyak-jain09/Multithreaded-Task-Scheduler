#pragma once

#include <chrono>
#include <string>

namespace scheduler {

using TaskId = uint64_t;

enum class Priority {
    LOW = 0,
    MEDIUM = 1,
    HIGH = 2
};

enum class TaskState {
    CREATED,
    WAITING,
    READY,
    RUNNING,
    COMPLETED,
    FAILED,
    CANCELLED,
    BLOCKED
};

inline std::string toString(TaskState state) {
    switch (state) {
        case TaskState::CREATED: return "CREATED";
        case TaskState::WAITING: return "WAITING";
        case TaskState::READY: return "READY";
        case TaskState::RUNNING: return "RUNNING";
        case TaskState::COMPLETED: return "COMPLETED";
        case TaskState::FAILED: return "FAILED";
        case TaskState::CANCELLED: return "CANCELLED";
        case TaskState::BLOCKED: return "BLOCKED";
    }
    return "UNKNOWN";
}

struct TaskTimeStats {
    std::chrono::steady_clock::time_point creation_time;
    std::chrono::steady_clock::time_point ready_time;
    std::chrono::steady_clock::time_point start_time;
    std::chrono::steady_clock::time_point completion_time;
};

} // namespace scheduler

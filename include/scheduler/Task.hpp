#pragma once

#include "Types.hpp"
#include <functional>
#include <memory>

namespace scheduler {

struct Task {
    TaskId id;
    Priority priority;
    TaskState state{TaskState::CREATED};
    TaskTimeStats stats;
    std::function<void()> execute;
    std::function<void(const std::string&)> on_cancel;

    Task(TaskId id, Priority priority, std::function<void()> execute, std::function<void(const std::string&)> on_cancel)
        : id(id), priority(priority), execute(std::move(execute)), on_cancel(std::move(on_cancel)) {}
};

} // namespace scheduler

#pragma once

#include "Types.hpp"
#include "Task.hpp"
#include <unordered_map>
#include <vector>
#include <mutex>
#include <memory>
#include <set>

namespace scheduler {

class TaskGraph {
public:
    TaskGraph() = default;

    // Registers a task in the graph. Returns true if successful.
    bool addTask(std::shared_ptr<Task> task);

    // Adds a dependency: child depends on parent (parent -> child edge).
    // Returns true if dependency added successfully.
    // Returns false if self-dependency, cycle detected, or if tasks do not exist.
    bool addDependency(TaskId parent_id, TaskId child_id);

    // Attempts to transition a task to RUNNING. Returns true if successful.
    bool transitionToRunning(TaskId id);

    // Completes a task. Returns a vector of dependent tasks that are now READY.
    std::vector<std::shared_ptr<Task>> completeTask(TaskId id, std::chrono::steady_clock::time_point completion_time);

    // Fails a task. Returns a list of dependent tasks that have become BLOCKED recursively.
    std::vector<std::shared_ptr<Task>> failTask(TaskId id, std::chrono::steady_clock::time_point completion_time);

    // Cancels a task. Returns a pair:
    // first: bool (whether target task itself was successfully cancelled).
    // second: vector of dependent tasks that became BLOCKED recursively.
    std::pair<bool, std::vector<std::shared_ptr<Task>>> cancelTask(TaskId id);

    // Checks if the graph contains any cycles.
    bool hasCycle() const;

    // Checks if a task exists.
    bool hasTask(TaskId id) const;

    // Gets a task pointer by ID (thread-safe).
    std::shared_ptr<Task> getTask(TaskId id) const;

    std::mutex& getMutex() { return mutex_; }

private:
    // Helper to check if a path exists from start to target.
    bool isReachable(TaskId start, TaskId target) const;

    // Recursively marks dependents as BLOCKED.
    void propagateBlocked(TaskId parent_id, std::vector<std::shared_ptr<Task>>& newly_blocked);

    mutable std::mutex mutex_;
    std::unordered_map<TaskId, std::shared_ptr<Task>> tasks_;
    std::unordered_map<TaskId, std::vector<TaskId>> adj_;       // parent -> list of children
    std::unordered_map<TaskId, std::vector<TaskId>> rev_adj_;   // child -> list of parents
    std::unordered_map<TaskId, size_t> in_degree_;             // child -> remaining unresolved dependencies
};

} // namespace scheduler

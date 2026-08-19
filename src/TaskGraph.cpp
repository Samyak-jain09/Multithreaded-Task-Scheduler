#include "../include/scheduler/TaskGraph.hpp"
#include <queue>

namespace scheduler {

bool TaskGraph::addTask(std::shared_ptr<Task> task) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!task) return false;
    TaskId id = task->id;
    if (tasks_.find(id) != tasks_.end()) {
        return false;
    }
    tasks_[id] = task;
    in_degree_[id] = 0;
    
    // Default state for task with no dependencies is READY.
    // If dependencies are added later or at submission, state is adjusted.
    task->state = TaskState::READY;
    return true;
}

bool TaskGraph::addDependency(TaskId parent_id, TaskId child_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    // Check existence
    auto parent_it = tasks_.find(parent_id);
    auto child_it = tasks_.find(child_id);
    if (parent_it == tasks_.end() || child_it == tasks_.end()) {
        return false;
    }

    if (parent_id == child_id) {
        return false; // self-dependency
    }

    // Check duplicate dependency
    auto& parents = rev_adj_[child_id];
    if (std::find(parents.begin(), parents.end(), parent_id) != parents.end()) {
        return true; // Already exists, return true to be idempotent
    }

    // Cycle detection: if child_id can reach parent_id, then parent_id -> child_id creates a cycle
    if (isReachable(child_id, parent_id)) {
        return false; 
    }

    // Insert edge
    adj_[parent_id].push_back(child_id);
    parents.push_back(parent_id);

    auto& child_task = child_it->second;
    auto& parent_task = parent_it->second;

    if (parent_task->state == TaskState::COMPLETED) {
        // Parent is already completed, no need to wait for it.
    } else if (parent_task->state == TaskState::FAILED || 
               parent_task->state == TaskState::CANCELLED || 
               parent_task->state == TaskState::BLOCKED) {
        // Parent is failed/cancelled/blocked, child must become BLOCKED
        if (child_task->state != TaskState::BLOCKED) {
            child_task->state = TaskState::BLOCKED;
            std::vector<std::shared_ptr<Task>> newly_blocked;
            propagateBlocked(child_id, newly_blocked);
        }
    } else {
        // Parent is not completed yet (e.g. CREATED, WAITING, READY, RUNNING)
        in_degree_[child_id]++;
        child_task->state = TaskState::WAITING;
    }

    return true;
}

bool TaskGraph::transitionToRunning(TaskId id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = tasks_.find(id);
    if (it == tasks_.end()) return false;

    auto& task = it->second;
    if (task->state == TaskState::READY) {
        task->state = TaskState::RUNNING;
        return true;
    }
    return false;
}

std::vector<std::shared_ptr<Task>> TaskGraph::completeTask(TaskId id, std::chrono::steady_clock::time_point completion_time) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::shared_ptr<Task>> ready_tasks;

    auto it = tasks_.find(id);
    if (it == tasks_.end()) return ready_tasks;

    auto& task = it->second;
    task->state = TaskState::COMPLETED;
    task->stats.completion_time = completion_time;

    // Notify dependents
    for (TaskId child_id : adj_[id]) {
        auto child_it = tasks_.find(child_id);
        if (child_it == tasks_.end()) continue;

        auto& child_task = child_it->second;
        if (child_task->state == TaskState::WAITING) {
            in_degree_[child_id]--;
            if (in_degree_[child_id] == 0) {
                child_task->state = TaskState::READY;
                ready_tasks.push_back(child_task);
            }
        }
    }

    return ready_tasks;
}

std::vector<std::shared_ptr<Task>> TaskGraph::failTask(TaskId id, std::chrono::steady_clock::time_point completion_time) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::shared_ptr<Task>> blocked_tasks;

    auto it = tasks_.find(id);
    if (it == tasks_.end()) return blocked_tasks;

    auto& task = it->second;
    task->state = TaskState::FAILED;
    task->stats.completion_time = completion_time;

    // Propagate BLOCKED to all downstream tasks recursively
    propagateBlocked(id, blocked_tasks);

    return blocked_tasks;
}

std::pair<bool, std::vector<std::shared_ptr<Task>>> TaskGraph::cancelTask(TaskId id) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::shared_ptr<Task>> blocked_tasks;

    auto it = tasks_.find(id);
    if (it == tasks_.end()) return {false, blocked_tasks};

    auto& task = it->second;
    // Cancellation is only allowed for tasks that have not started execution.
    if (task->state == TaskState::CREATED || 
        task->state == TaskState::WAITING || 
        task->state == TaskState::READY) {
        
        task->state = TaskState::CANCELLED;
        task->stats.completion_time = std::chrono::steady_clock::now();
        
        propagateBlocked(id, blocked_tasks);
        return {true, blocked_tasks};
    }

    return {false, blocked_tasks};
}

bool TaskGraph::hasCycle() const {
    std::lock_guard<std::mutex> lock(mutex_);
    
    // Kahn's algorithm or DFS for cycle detection across the entire graph
    std::unordered_map<TaskId, size_t> temp_in_degree;
    std::queue<TaskId> q;

    for (const auto& [id, task] : tasks_) {
        // Calculate current full in-degrees
        size_t count = 0;
        auto rev_it = rev_adj_.find(id);
        if (rev_it != rev_adj_.end()) {
            count = rev_it->second.size();
        }
        temp_in_degree[id] = count;
        if (count == 0) {
            q.push(id);
        }
    }

    size_t visited_count = 0;
    while (!q.empty()) {
        TaskId curr = q.front();
        q.pop();
        visited_count++;

        auto adj_it = adj_.find(curr);
        if (adj_it != adj_.end()) {
            for (TaskId child : adj_it->second) {
                temp_in_degree[child]--;
                if (temp_in_degree[child] == 0) {
                    q.push(child);
                }
            }
        }
    }

    return visited_count < tasks_.size();
}

bool TaskGraph::hasTask(TaskId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return tasks_.find(id) != tasks_.end();
}

std::shared_ptr<Task> TaskGraph::getTask(TaskId id) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = tasks_.find(id);
    if (it != tasks_.end()) {
        return it->second;
    }
    return nullptr;
}

bool TaskGraph::isReachable(TaskId start, TaskId target) const {
    // DFS helper
    std::set<TaskId> visited;
    std::vector<TaskId> stack;
    stack.push_back(start);

    while (!stack.empty()) {
        TaskId curr = stack.back();
        stack.pop_back();

        if (curr == target) {
            return true;
        }

        if (visited.find(curr) == visited.end()) {
            visited.insert(curr);
            auto it = adj_.find(curr);
            if (it != adj_.end()) {
                for (TaskId neighbor : it->second) {
                    stack.push_back(neighbor);
                }
            }
        }
    }

    return false;
}

void TaskGraph::propagateBlocked(TaskId parent_id, std::vector<std::shared_ptr<Task>>& newly_blocked) {
    auto it = adj_.find(parent_id);
    if (it == adj_.end()) return;

    for (TaskId child_id : it->second) {
        auto child_it = tasks_.find(child_id);
        if (child_it == tasks_.end()) continue;

        auto& child_task = child_it->second;
        if (child_task->state != TaskState::BLOCKED && 
            child_task->state != TaskState::COMPLETED && 
            child_task->state != TaskState::FAILED && 
            child_task->state != TaskState::CANCELLED) {
            
            child_task->state = TaskState::BLOCKED;
            child_task->stats.completion_time = std::chrono::steady_clock::now();
            newly_blocked.push_back(child_task);
            
            // Recurse
            propagateBlocked(child_id, newly_blocked);
        }
    }
}

} // namespace scheduler

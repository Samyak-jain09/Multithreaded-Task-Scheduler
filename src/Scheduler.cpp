#include "../include/scheduler/Scheduler.hpp"

namespace scheduler {

Scheduler::Scheduler(size_t num_workers, double aging_factor)
    : queue_(aging_factor), worker_pool_(num_workers, queue_, graph_, stats_) {
    worker_pool_.start();
}

Scheduler::~Scheduler() {
    shutdown();
}

void Scheduler::submitTaskInternal(std::shared_ptr<Task> task, const std::vector<TaskId>& dependencies) {
    if (is_shutdown_.load()) {
        task->state = TaskState::BLOCKED;
        if (task->on_cancel) {
            task->on_cancel("Scheduler is shutting down");
        }
        stats_.recordBlocked();
        return;
    }

    graph_.addTask(task);
    stats_.recordSubmitted();

    // Add dependencies
    for (TaskId dep_id : dependencies) {
        graph_.addDependency(dep_id, task->id);
    }

    // After adding dependencies, check the task state
    auto current_state = task->state;
    if (current_state == TaskState::READY) {
        stats_.recordQueued();
        queue_.enqueue(task);
    } else if (current_state == TaskState::BLOCKED) {
        if (task->on_cancel) {
            task->on_cancel("Task blocked by dependency failure/cancellation during submission");
        }
        stats_.recordBlocked();
    }
    // If it's WAITING, it will be enqueued when its dependencies complete
}

bool Scheduler::addDependency(TaskId child, TaskId parent) {
    if (is_shutdown_.load()) return false;

    // Check if the dependency can be added
    bool success = graph_.addDependency(parent, child);
    if (success) {
        auto task = graph_.getTask(child);
        if (task) {
            if (task->state == TaskState::WAITING) {
                // If it was in the ready queue, remove it because it's now WAITING
                if (queue_.remove(child)) {
                    stats_.recordDequeuedCancelledOrBlocked();
                }
            } else if (task->state == TaskState::BLOCKED) {
                if (task->on_cancel) {
                    task->on_cancel("Task blocked by dependency added at runtime");
                }
                if (queue_.remove(child)) {
                    stats_.recordDequeuedCancelledOrBlocked();
                }
                stats_.recordBlocked();
            }
        }
    }
    return success;
}

bool Scheduler::cancel(TaskId id) {
    if (is_shutdown_.load()) return false;

    auto [cancelled, blocked_tasks] = graph_.cancelTask(id);
    if (cancelled) {
        auto task = graph_.getTask(id);
        if (task && task->on_cancel) {
            task->on_cancel("Task was cancelled explicitly");
        }
        // Remove the cancelled task itself from the queue
        if (queue_.remove(id)) {
            stats_.recordDequeuedCancelledOrBlocked();
        }
        stats_.recordCancelled();

        // Remove any newly blocked downstream tasks from the queue
        for (const auto& blocked_task : blocked_tasks) {
            if (blocked_task->on_cancel) {
                blocked_task->on_cancel("Task blocked due to parent task cancellation");
            }
            if (queue_.remove(blocked_task->id)) {
                stats_.recordDequeuedCancelledOrBlocked();
            }
            stats_.recordBlocked();
        }
        return true;
    }
    return false;
}

void Scheduler::shutdown() {
    bool expected = false;
    if (is_shutdown_.compare_exchange_strong(expected, true)) {
        worker_pool_.shutdown();
        queue_.clear();
    }
}

} // namespace scheduler

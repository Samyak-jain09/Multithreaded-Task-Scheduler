#pragma once

#include "Types.hpp"
#include "Task.hpp"
#include "TaskGraph.hpp"
#include "PriorityQueue.hpp"
#include "WorkerPool.hpp"
#include "Statistics.hpp"

#include <memory>
#include <future>
#include <vector>
#include <atomic>
#include <type_traits>

namespace scheduler {

template <typename T>
struct TaskHandle {
    TaskId id;
    std::shared_future<T> future;

    // Implicit conversion to TaskId for dependency addition APIs
    operator TaskId() const { return id; }

    T get() {
        return future.get();
    }

    void wait() const {
        future.wait();
    }
};

class Scheduler {
public:
    explicit Scheduler(size_t num_workers, double aging_factor = 0.1);
    ~Scheduler();

    // Submit a task with priority and optional dependencies
    template <typename Func>
    auto submit(Func&& func, Priority priority = Priority::MEDIUM, const std::vector<TaskId>& dependencies = {})
        -> TaskHandle<typename std::invoke_result_t<Func>> {
        
        using ReturnType = typename std::invoke_result_t<Func>;
        
        TaskId id = next_id_++;
        auto promise = std::make_shared<std::promise<ReturnType>>();
        std::shared_future<ReturnType> shared_fut(promise->get_future());

        auto task_run = [func = std::forward<Func>(func), promise]() mutable {
            try {
                if constexpr (std::is_void_v<ReturnType>) {
                    func();
                    promise->set_value();
                } else {
                    promise->set_value(func());
                }
            } catch (...) {
                promise->set_exception(std::current_exception());
                std::rethrow_exception(std::current_exception());
            }
        };

        auto on_cancel = [promise](const std::string& reason) {
            try {
                promise->set_exception(std::make_exception_ptr(std::runtime_error(reason)));
            } catch (...) {}
        };

        auto task = std::make_shared<Task>(id, priority, std::move(task_run), std::move(on_cancel));
        task->stats.creation_time = std::chrono::steady_clock::now();

        submitTaskInternal(task, dependencies);

        return TaskHandle<ReturnType>{id, shared_fut};
    }

    // Explicitly add dependency: child depends on parent
    bool addDependency(TaskId child, TaskId parent);

    // Cancel a task that has not started executing
    bool cancel(TaskId id);

    // Gracefully shut down the scheduler
    void shutdown();

    // Get statistics
    const Statistics& getStatistics() const { return stats_; }

private:
    void submitTaskInternal(std::shared_ptr<Task> task, const std::vector<TaskId>& dependencies);

    std::atomic<TaskId> next_id_{1};
    std::atomic<bool> is_shutdown_{false};

    Statistics stats_;
    TaskGraph graph_;
    PriorityQueue queue_;
    WorkerPool worker_pool_;
};

} // namespace scheduler

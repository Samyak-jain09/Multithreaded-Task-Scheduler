# Scheduler API Reference

This file lists the public types and function signatures exported by the Scheduler headers.

Namespace: `scheduler`

Types & enums

- `using TaskId = uint64_t;`
- `enum class Priority { LOW = 0, MEDIUM = 1, HIGH = 2 }`
- `enum class TaskState { CREATED, WAITING, READY, RUNNING, COMPLETED, FAILED, CANCELLED, BLOCKED }`

Task timing struct

- `struct TaskTimeStats` with fields:
  - `creation_time`, `ready_time`, `start_time`, `completion_time` (all `std::chrono::steady_clock::time_point`).

Task

- `struct Task`:
  - `TaskId id;`
  - `Priority priority;`
  - `TaskState state;`
  - `TaskTimeStats stats;`
  - `std::function<void()> execute;`
  - `std::function<void(const std::string&)> on_cancel;`
  - `Task(TaskId id, Priority priority, std::function<void()> execute, std::function<void(const std::string&)> on_cancel)`

TaskHandle (template)

- `template <typename T> struct TaskHandle { TaskId id; std::shared_future<T> future; operator TaskId() const; T get(); void wait() const; }`

Scheduler

- `class Scheduler` (public):
  - `explicit Scheduler(size_t num_workers, double aging_factor = 0.1);`
  - `~Scheduler();`
  - `template <typename Func> auto submit(Func&& func, Priority priority = Priority::MEDIUM, const std::vector<TaskId>& dependencies = {}) -> TaskHandle<typename std::invoke_result_t<Func>>;`
  - `bool addDependency(TaskId child, TaskId parent);`  // explicit dependency addition
  - `bool cancel(TaskId id);` // cancel a not-yet-running task
  - `void shutdown();` // graceful shutdown
  - `const Statistics& getStatistics() const;`

PriorityQueue

- `class PriorityQueue`:
  - `explicit PriorityQueue(double aging_factor = 0.1);`
  - `void enqueue(std::shared_ptr<Task> task);`
  - `std::shared_ptr<Task> dequeue(const std::atomic<bool>& shutdown_flag);` // blocks until task or shutdown
  - `bool remove(TaskId id);` // remove specific task from queue
  - `void clear();`
  - `size_t size() const;`
  - `bool empty() const;`
  - `void notifyAll();`

TaskGraph

- `class TaskGraph`:
  - `bool addTask(std::shared_ptr<Task> task);`
  - `bool addDependency(TaskId parent_id, TaskId child_id);` // parent -> child edge
  - `bool transitionToRunning(TaskId id);`
  - `std::vector<std::shared_ptr<Task>> completeTask(TaskId id, std::chrono::steady_clock::time_point completion_time);`
  - `std::vector<std::shared_ptr<Task>> failTask(TaskId id, std::chrono::steady_clock::time_point completion_time);`
  - `std::pair<bool, std::vector<std::shared_ptr<Task>>> cancelTask(TaskId id);`
  - `bool hasCycle() const;`
  - `bool hasTask(TaskId id) const;`
  - `std::shared_ptr<Task> getTask(TaskId id) const;`
  - `std::mutex& getMutex();`

WorkerPool

- `class WorkerPool`:
  - `WorkerPool(size_t num_threads, PriorityQueue& queue, TaskGraph& graph, Statistics& stats);`
  - `~WorkerPool();`
  - `void start();`
  - `void shutdown();`

Statistics

- `class Statistics` (thread-safe counters):
  - `void recordSubmitted();`
  - `void recordCompleted(std::chrono::microseconds wait_time, std::chrono::microseconds exec_time);`
  - `void recordFailed(std::chrono::microseconds wait_time, std::chrono::microseconds exec_time);`
  - `void recordCancelled();`
  - `void recordBlocked();`
  - `void recordRunning();`
  - `void recordQueued();`
  - `void recordDequeuedCancelledOrBlocked();`
  - getters: `getSubmitted()`, `getCompleted()`, `getFailed()`, `getCancelled()`, `getBlocked()`, `getCurrentlyRunning()`, `getCurrentlyQueued()`, `getPeakConcurrentTasks()`, `getAverageQueueWaitTimeMs()`, `getAverageExecutionTimeMs()`, `getMaxExecutionTimeMs()`

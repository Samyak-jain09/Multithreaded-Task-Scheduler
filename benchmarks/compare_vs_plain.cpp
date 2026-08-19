#include "../include/scheduler/Scheduler.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>
#include <vector>

namespace {

using scheduler::Priority;
using scheduler::Scheduler;

struct TaskSpec {
    uint64_t work;
    int priority;
};

uint64_t expensiveWork(uint64_t iterations) {
    uint64_t acc = 0;
    for (uint64_t i = 0; i < iterations; ++i) {
        acc += (i * 17ULL + 13ULL) % 9973ULL;
        acc ^= (acc << 7) | (acc >> 61);
    }
    return acc;
}

std::vector<TaskSpec> makeBurstyWorkload(size_t tasks) {
    std::vector<TaskSpec> out;
    out.reserve(tasks);

    for (size_t i = 0; i < tasks; ++i) {
        int priority = 0;
        uint64_t work = 80000ULL + ((i * 173ULL) % 120000ULL);

        if (i < tasks / 5) {
            priority = 2;
            work += 2000000ULL;
        } else if (i < tasks * 3 / 5) {
            priority = 1;
            work += 400000ULL;
        } else {
            priority = 0;
            work += 120000ULL;
        }

        if (i % 11 == 0) {
            priority = 2;
            work += 1800000ULL;
        }

        out.push_back({work, priority});
    }
    return out;
}

struct Result {
    std::string label;
    double runtime_ms{0.0};
    double throughput_tasks_per_sec{0.0};
};

Result runPlainStaticChunkThreadPool(const std::vector<TaskSpec>& tasks, size_t workers) {
    std::vector<std::thread> threads;
    threads.reserve(workers);

    std::atomic<uint64_t> total_work{0};
    const size_t chunk = (tasks.size() + workers - 1) / workers;

    auto start = std::chrono::steady_clock::now();

    for (size_t w = 0; w < workers; ++w) {
        size_t begin = w * chunk;
        size_t end = std::min(begin + chunk, tasks.size());
        threads.emplace_back([&, begin, end]() {
            for (size_t i = begin; i < end; ++i) {
                total_work.fetch_add(expensiveWork(tasks[i].work), std::memory_order_relaxed);
            }
        });
    }

    for (auto& t : threads) {
        t.join();
    }

    auto end = std::chrono::steady_clock::now();
    double runtime_ms = std::chrono::duration<double, std::milli>(end - start).count();
    Result result{"plain_static_chunk", runtime_ms, (tasks.size() / (runtime_ms / 1000.0))};
    return result;
}

Result runSchedulerDynamicQueue(const std::vector<TaskSpec>& tasks, size_t workers) {
    Scheduler scheduler(workers, 0.35);
    std::vector<scheduler::TaskHandle<uint64_t>> handles;
    handles.reserve(tasks.size());

    auto start = std::chrono::steady_clock::now();

    for (size_t i = 0; i < tasks.size(); ++i) {
        const auto& item = tasks[i];
        Priority p = (item.priority == 2) ? Priority::HIGH : (item.priority == 1 ? Priority::MEDIUM : Priority::LOW);
        handles.push_back(scheduler.submit([work = item.work]() {
            return expensiveWork(work);
        }, p));
    }

    for (auto& h : handles) {
        h.get();
    }

    auto end = std::chrono::steady_clock::now();
    double runtime_ms = std::chrono::duration<double, std::milli>(end - start).count();
    Result result{"scheduler_dynamic", runtime_ms, (tasks.size() / (runtime_ms / 1000.0))};
    scheduler.shutdown();
    return result;
}

void printHeader() {
    std::cout << "label,workers,tasks,runtime_ms,throughput_tasks_sec,relative_to_plain" << std::endl;
}

void printResult(const Result& result, size_t workers, size_t tasks, double plain_runtime_ms) {
    double relative = (plain_runtime_ms == 0.0) ? 0.0 : (result.runtime_ms / plain_runtime_ms);
    std::cout << result.label << ","
              << workers << ","
              << tasks << ","
              << result.runtime_ms << ","
              << result.throughput_tasks_per_sec << ","
              << relative << std::endl;
}

}  // namespace

int main() {
    const size_t workers = 8;
    const size_t tasks = 4000;
    const auto workload = makeBurstyWorkload(tasks);

    auto plain = runPlainStaticChunkThreadPool(workload, workers);
    auto sched = runSchedulerDynamicQueue(workload, workers);

    printHeader();
    printResult(plain, workers, tasks, plain.runtime_ms);
    printResult(sched, workers, tasks, plain.runtime_ms);

    std::cout << "\nSummary:" << std::endl;
    std::cout << "plain_static_chunk runtime_ms=" << plain.runtime_ms << std::endl;
    std::cout << "scheduler_dynamic runtime_ms=" << sched.runtime_ms << std::endl;
    std::cout << "scheduler_vs_plain_ratio=" << (sched.runtime_ms / plain.runtime_ms) << std::endl;
    std::cout << "Why scheduler can win: the plain version statically partitions work, so a few overload-heavy chunks create long tails; the scheduler keeps all workers fed from a shared ready queue and prioritizes urgent work." << std::endl;

    return 0;
}

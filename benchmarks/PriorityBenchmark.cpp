#include "../include/scheduler/Scheduler.hpp"
#include "BenchmarkUtils.hpp"
#include <iostream>
#include <vector>
#include <chrono>
#include <mutex>
#include <cassert>
#include <algorithm>

namespace scheduler {
namespace benchmark {

struct TaskLatencyRecord {
    Priority priority;
    std::chrono::steady_clock::time_point submission_time;
    std::chrono::steady_clock::time_point start_time;
    std::chrono::steady_clock::time_point completion_time;
};

void runPriority(const CommandLineParser& parser) {
    int tasks_per_priority = parser.getInt("tasks", 500);
    int workers = parser.getInt("workers", 2);

    std::cout << "\n=== PRIORITY SCHEDULING BENCHMARK ===" << std::endl;

    {
        std::cout << "Running deterministic order test (1 worker)..." << std::endl;
        Scheduler scheduler(1);

        std::promise<void> block_promise;
        std::shared_future<void> block_fut(block_promise.get_future());
        auto blocker = scheduler.submit([block_fut]() { block_fut.wait(); });

        std::mutex order_mutex;
        std::vector<std::string> start_order;

        auto submit_task = [&](const std::string& label, Priority priority) {
            return scheduler.submit([&start_order, &order_mutex, label]() {
                std::lock_guard<std::mutex> lock(order_mutex);
                start_order.push_back(label);
            }, priority);
        };

        auto L1 = submit_task("LOW_1", Priority::LOW);
        auto L2 = submit_task("LOW_2", Priority::LOW);
        auto H1 = submit_task("HIGH_1", Priority::HIGH);
        auto H2 = submit_task("HIGH_2", Priority::HIGH);
        auto M1 = submit_task("MEDIUM_1", Priority::MEDIUM);
        auto M2 = submit_task("MEDIUM_2", Priority::MEDIUM);

        block_promise.set_value();
        blocker.wait();

        L1.wait(); L2.wait(); H1.wait(); H2.wait(); M1.wait(); M2.wait();

        std::lock_guard<std::mutex> lock(order_mutex);
        std::cout << "Execution Order: ";
        for (const auto& l : start_order) std::cout << l << " ";
        std::cout << std::endl;

        bool order_correct = true;
        if (start_order.size() == 6) {
            auto is_high = [](const std::string& s) { return s.rfind("HIGH", 0) == 0; };
            auto is_medium = [](const std::string& s) { return s.rfind("MEDIUM", 0) == 0; };
            auto is_low = [](const std::string& s) { return s.rfind("LOW", 0) == 0; };

            if (!is_high(start_order[0]) || !is_high(start_order[1]) ||
                !is_medium(start_order[2]) || !is_medium(start_order[3]) ||
                !is_low(start_order[4]) || !is_low(start_order[5])) {
                order_correct = false;
            }
        } else {
            order_correct = false;
        }
        std::cout << "Order Validation: " << (order_correct ? "PASSED" : "FAILED") << std::endl;
    }

    {
        std::vector<TaskLatencyRecord> records;
        std::mutex records_mutex;

        Scheduler scheduler(workers);

        std::promise<void> block_promise;
        std::shared_future<void> block_fut(block_promise.get_future());
        auto blocker = scheduler.submit([block_fut]() { block_fut.wait(); }, Priority::HIGH);

        std::vector<TaskHandle<void>> handles;
        handles.reserve(tasks_per_priority * 3);

        for (int p = 0; p < 3; ++p) {
            Priority priority = static_cast<Priority>(p);
            for (int i = 0; i < tasks_per_priority; ++i) {
                auto sub_time = std::chrono::steady_clock::now();
                auto handle = scheduler.submit([&records, &records_mutex, priority, sub_time]() {
                    auto start_time = std::chrono::steady_clock::now();
                    volatile int x = 0;
                    for (int j = 0; j < 1000; ++j) x += j;
                    auto comp_time = std::chrono::steady_clock::now();

                    std::lock_guard<std::mutex> lock(records_mutex);
                    records.push_back({priority, sub_time, start_time, comp_time});
                }, priority);
                handles.push_back(handle);
            }
        }

        block_promise.set_value();
        blocker.wait();

        for (auto& handle : handles) {
            handle.wait();
        }

        std::vector<double> high_wait_us, med_wait_us, low_wait_us;
        double max_high = 0, max_med = 0, max_low = 0;
        for (const auto& r : records) {
            double wait_us = std::chrono::duration_cast<std::chrono::microseconds>(r.start_time - r.submission_time).count();
            if (r.priority == Priority::HIGH) {
                high_wait_us.push_back(wait_us);
                max_high = std::max(max_high, wait_us);
            } else if (r.priority == Priority::MEDIUM) {
                med_wait_us.push_back(wait_us);
                max_med = std::max(max_med, wait_us);
            } else if (r.priority == Priority::LOW) {
                low_wait_us.push_back(wait_us);
                max_low = std::max(max_low, wait_us);
            }
        }

        auto high_stats = computeLatencyStats(high_wait_us);
        auto med_stats = computeLatencyStats(med_wait_us);
        auto low_stats = computeLatencyStats(low_wait_us);

        std::cout << "\npriority,tasks,avg_wait_us,p50_wait_us,p95_wait_us,p99_wait_us,max_wait_us" << std::endl;
        std::cout << "HIGH," << high_wait_us.size() << "," << high_stats.mean_us << "," << high_stats.p50_us << "," << high_stats.p95_us << "," << high_stats.p99_us << "," << max_high << std::endl;
        std::cout << "MEDIUM," << med_wait_us.size() << "," << med_stats.mean_us << "," << med_stats.p50_us << "," << med_stats.p95_us << "," << med_stats.p99_us << "," << max_med << std::endl;
        std::cout << "LOW," << low_wait_us.size() << "," << low_stats.mean_us << "," << low_stats.p50_us << "," << low_stats.p95_us << "," << low_stats.p99_us << "," << max_low << std::endl;
    }
}

} // namespace benchmark
} // namespace scheduler

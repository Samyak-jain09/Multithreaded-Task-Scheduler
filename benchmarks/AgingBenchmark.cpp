#include "../include/scheduler/Scheduler.hpp"
#include "BenchmarkUtils.hpp"
#include <iostream>
#include <vector>
#include <chrono>
#include <mutex>
#include <thread>
#include <atomic>
#include <algorithm>

namespace scheduler {
namespace benchmark {

struct AgingMetrics {
    double avg_low_wait_ms;
    double max_low_wait_ms;
    double p50_low_wait_ms;
    double p95_low_wait_ms;
    double p99_low_wait_ms;
    double high_throughput;
    double overall_throughput;
    double total_runtime_ms;
};

static AgingMetrics runAgingTest(double aging_factor, int workers) {
    Scheduler scheduler(workers, aging_factor);

    std::vector<std::chrono::steady_clock::time_point> low_sub_times;
    std::vector<double> low_wait_times;
    std::mutex wait_times_mutex;

    std::atomic<int> high_completed{0};
    std::atomic<bool> run_high{true};

    std::thread high_producer([&]() {
        while (run_high.load()) {
            if (scheduler.getStatistics().getCurrentlyQueued() < 100) {
                scheduler.submit([&]() {
                    high_completed++;
                    volatile int x = 0;
                    for (int j = 0; j < 2000; ++j) x += j;
                }, Priority::HIGH);
            } else {
                std::this_thread::sleep_for(std::chrono::microseconds(50));
            }
        }
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    auto start_time = std::chrono::steady_clock::now();

    const int low_tasks = 20;
    std::vector<TaskHandle<void>> low_handles;
    low_handles.reserve(low_tasks);

    for (int i = 0; i < low_tasks; ++i) {
        auto sub_time = std::chrono::steady_clock::now();
        {
            std::lock_guard<std::mutex> lock(wait_times_mutex);
            low_sub_times.push_back(sub_time);
        }

        auto handle = scheduler.submit([&low_wait_times, &wait_times_mutex, sub_time]() {
            auto start_time = std::chrono::steady_clock::now();
            double wait_ms = std::chrono::duration<double, std::milli>(start_time - sub_time).count();
            std::lock_guard<std::mutex> lock(wait_times_mutex);
            low_wait_times.push_back(wait_ms);
        }, Priority::LOW);

        low_handles.push_back(handle);
    }

    std::this_thread::sleep_for(std::chrono::seconds(2));

    run_high.store(false);
    high_producer.join();

    for (auto& handle : low_handles) {
        handle.wait();
    }

    auto end_time = std::chrono::steady_clock::now();
    double total_ms = std::chrono::duration<double, std::milli>(end_time - start_time).count();

    double max_wait = 0.0;
    double sum_wait = 0.0;
    
    std::sort(low_wait_times.begin(), low_wait_times.end());
    for (double wait : low_wait_times) {
        max_wait = std::max(max_wait, wait);
        sum_wait += wait;
    }
    double avg_wait = low_wait_times.empty() ? 0.0 : (sum_wait / low_wait_times.size());

    double p50 = low_wait_times.empty() ? 0.0 : low_wait_times[low_wait_times.size() * 0.50];
    double p95 = low_wait_times.empty() ? 0.0 : low_wait_times[low_wait_times.size() * 0.95];
    double p99 = low_wait_times.empty() ? 0.0 : low_wait_times[low_wait_times.size() * 0.99];

    AgingMetrics metrics;
    metrics.avg_low_wait_ms = avg_wait;
    metrics.max_low_wait_ms = max_wait;
    metrics.p50_low_wait_ms = p50;
    metrics.p95_low_wait_ms = p95;
    metrics.p99_low_wait_ms = p99;
    metrics.high_throughput = high_completed.load() / (total_ms / 1000.0);
    metrics.overall_throughput = (high_completed.load() + low_tasks) / (total_ms / 1000.0);
    metrics.total_runtime_ms = total_ms;

    return metrics;
}

void runAging(const CommandLineParser& parser) {
    int workers = parser.getInt("workers", 2);
    double aging_factor = parser.getDouble("aging-factor", 2.0); // Use 2.0 to ensure aging kicks in quickly

    std::cout << "\n=== PRIORITY AGING BENCHMARK ===" << std::endl;
    std::cout << "Sustaining high-priority queue pressure for 2 seconds..." << std::endl;
    
    std::cout << "Running Configuration A: Aging Disabled..." << std::endl;
    auto stats_no_aging = runAgingTest(0.0, workers);

    std::cout << "Running Configuration B: Aging Enabled (factor = " << aging_factor << ")..." << std::endl;
    auto stats_aging = runAgingTest(aging_factor, workers);

    std::cout << "\nMetric,No Aging (Strict Priority),Aging Enabled" << std::endl;
    std::cout << "Avg Low Wait (ms)," << stats_no_aging.avg_low_wait_ms << "," << stats_aging.avg_low_wait_ms << std::endl;
    std::cout << "Max Low Wait (ms)," << stats_no_aging.max_low_wait_ms << "," << stats_aging.max_low_wait_ms << std::endl;
    std::cout << "P50 Low Wait (ms)," << stats_no_aging.p50_low_wait_ms << "," << stats_aging.p50_low_wait_ms << std::endl;
    std::cout << "P95 Low Wait (ms)," << stats_no_aging.p95_low_wait_ms << "," << stats_aging.p95_low_wait_ms << std::endl;
    std::cout << "P99 Low Wait (ms)," << stats_no_aging.p99_low_wait_ms << "," << stats_aging.p99_low_wait_ms << std::endl;
    std::cout << "High Throughput (tasks/s)," << stats_no_aging.high_throughput << "," << stats_aging.high_throughput << std::endl;
    std::cout << "Overall Throughput (tasks/s)," << stats_no_aging.overall_throughput << "," << stats_aging.overall_throughput << std::endl;
    std::cout << "Total Runtime (ms)," << stats_no_aging.total_runtime_ms << "," << stats_aging.total_runtime_ms << std::endl;
}

} // namespace benchmark
} // namespace scheduler

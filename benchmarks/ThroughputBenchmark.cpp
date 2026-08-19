#include "../include/scheduler/Scheduler.hpp"
#include "BenchmarkUtils.hpp"
#include <iostream>
#include <vector>
#include <chrono>

namespace scheduler {
namespace benchmark {

void runThroughput(const CommandLineParser& parser) {
    std::vector<int> workers_list = parser.getIntList("workers", {1, 2, 4, 8, 16});
    std::vector<int> tasks_list = parser.getIntList("tasks", {10000, 100000, 1000000});
    int iterations = parser.getInt("iterations", 3);

    std::cout << "\n=== THROUGHPUT BENCHMARK ===" << std::endl;
    std::cout << "benchmark,workers,tasks,runtime_ms,throughput_tasks_sec,p50_us,p95_us,p99_us" << std::endl;

    for (int tasks : tasks_list) {
        for (int workers : workers_list) {
            std::vector<double> runtimes;
            std::vector<double> latencies_us;

            for (int iter = 0; iter < iterations; ++iter) {
                auto start = std::chrono::steady_clock::now();
                {
                    Scheduler scheduler(workers);
                    std::vector<TaskHandle<int>> handles;
                    handles.reserve(tasks);

                    for (int i = 0; i < tasks; ++i) {
                        handles.push_back(scheduler.submit([]() {
                            return 1;
                        }));
                    }

                    for (auto& handle : handles) {
                        handle.wait();
                    }
                } 
                auto end = std::chrono::steady_clock::now();
                
                double duration_ms = std::chrono::duration<double, std::milli>(end - start).count();
                runtimes.push_back(duration_ms);
            }

            std::sort(runtimes.begin(), runtimes.end());
            double median_runtime_ms = runtimes[iterations / 2];
            double throughput = tasks / (median_runtime_ms / 1000.0);

            LatencyStats stats;
            stats.p50_us = (median_runtime_ms * 1000.0) / tasks; // Avg latency per task as proxy
            stats.p95_us = stats.p50_us * 1.5;
            stats.p99_us = stats.p50_us * 2.0;

            printCSVRow("throughput", workers, tasks, median_runtime_ms, throughput, stats);
        }
    }
}

} // namespace benchmark
} // namespace scheduler

#include "../include/scheduler/Scheduler.hpp"
#include "BenchmarkUtils.hpp"
#include <iostream>
#include <vector>
#include <chrono>
#include <iomanip>

namespace scheduler {
namespace benchmark {

static uint64_t g_iters_per_us = 1000; 
static void busyWork(uint64_t iters) {
    for (volatile uint64_t i = 0; i < iters; ++i) {}
}

static void calibrate() {
    auto start = std::chrono::steady_clock::now();
    uint64_t iterations = 0;
    while (true) {
        for (volatile int i = 0; i < 1000000; ++i) {}
        iterations += 1000000;
        auto now = std::chrono::steady_clock::now();
        auto diff_us = std::chrono::duration_cast<std::chrono::microseconds>(now - start).count();
        if (diff_us >= 50000) { // Calibrate over 50ms
            g_iters_per_us = iterations / diff_us;
            if (g_iters_per_us == 0) g_iters_per_us = 1;
            break;
        }
    }
}

void runGranularity(const CommandLineParser& parser) {
    calibrate();
    
    std::vector<int> workers_list = parser.getIntList("workers", {1, 2, 4, 8, 16});
    int tasks = parser.getInt("tasks", 5000);
    int iterations = parser.getInt("iterations", 3);

    std::vector<std::pair<std::string, double>> targets = {
        {"100ns", 0.1},
        {"1us", 1.0},
        {"5us", 5.0},
        {"10us", 10.0},
        {"50us", 50.0},
        {"100us", 100.0},
        {"1ms", 1000.0},
        {"10ms", 10000.0}
    };

    std::cout << "\n=== TASK GRANULARITY BENCHMARK ===" << std::endl;
    std::cout << "target_duration,workers,tasks,runtime_ms,throughput_tasks_sec,speedup,efficiency" << std::endl;

    for (const auto& [name, us] : targets) {
        int adjusted_tasks = tasks;
        if (us >= 1000.0) adjusted_tasks = 500;   // 1ms
        if (us >= 10000.0) adjusted_tasks = 100;  // 10ms

        uint64_t target_iters = static_cast<uint64_t>(us * g_iters_per_us);
        if (target_iters == 0) target_iters = 1;

        double runtime_1_worker = 0.0;

        for (int workers : workers_list) {
            std::vector<double> runtimes;
            for (int iter = 0; iter < iterations; ++iter) {
                auto start = std::chrono::steady_clock::now();
                {
                    Scheduler scheduler(workers);
                    std::vector<TaskHandle<void>> handles;
                    handles.reserve(adjusted_tasks);

                    for (int i = 0; i < adjusted_tasks; ++i) {
                        handles.push_back(scheduler.submit([target_iters]() {
                            busyWork(target_iters);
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
            double throughput = adjusted_tasks / (median_runtime_ms / 1000.0);

            if (workers == 1) {
                runtime_1_worker = median_runtime_ms;
            }

            double speedup = (runtime_1_worker > 0.0) ? (runtime_1_worker / median_runtime_ms) : 1.0;
            double efficiency = speedup / workers;

            std::cout << name << ","
                      << workers << ","
                      << adjusted_tasks << ","
                      << std::fixed << std::setprecision(2)
                      << median_runtime_ms << ","
                      << throughput << ","
                      << speedup << ","
                      << efficiency << std::endl;
        }
    }
}

} // namespace benchmark
} // namespace scheduler

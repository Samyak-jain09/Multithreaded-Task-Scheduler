#include "../include/scheduler/Scheduler.hpp"
#include "BenchmarkUtils.hpp"
#include <iostream>
#include <vector>
#include <chrono>
#include <iomanip>

namespace scheduler {
namespace benchmark {

static uint64_t cpuBoundWork() {
    uint64_t result = 0;
    for (int i = 0; i < 100000; ++i) {
        result += static_cast<uint64_t>(i) * i;
    }
    return result;
}

void runScalability(const CommandLineParser& parser) {
    std::vector<int> workers_list = parser.getIntList("workers", {1, 2, 4, 8, 16});
    int tasks = parser.getInt("tasks", 2000);
    int iterations = parser.getInt("iterations", 3);

    std::cout << "\n=== SCALABILITY BENCHMARK ===" << std::endl;
    std::cout << "workers,runtime_ms,speedup,efficiency" << std::endl;

    double runtime_1_worker = 0.0;

    for (int workers : workers_list) {
        std::vector<double> runtimes;
        for (int iter = 0; iter < iterations; ++iter) {
            auto start = std::chrono::steady_clock::now();
            {
                Scheduler scheduler(workers);
                std::vector<TaskHandle<uint64_t>> handles;
                handles.reserve(tasks);

                for (int i = 0; i < tasks; ++i) {
                    handles.push_back(scheduler.submit(cpuBoundWork));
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

        if (workers == 1) {
            runtime_1_worker = median_runtime_ms;
        }

        double speedup = (runtime_1_worker > 0) ? (runtime_1_worker / median_runtime_ms) : 1.0;
        double efficiency = speedup / workers;

        std::cout << workers << ","
                  << std::fixed << std::setprecision(2)
                  << median_runtime_ms << ","
                  << speedup << ","
                  << efficiency << std::endl;
    }
}

} // namespace benchmark
} // namespace scheduler

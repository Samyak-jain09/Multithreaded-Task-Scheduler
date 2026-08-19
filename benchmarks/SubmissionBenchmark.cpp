#include "../include/scheduler/Scheduler.hpp"
#include "BenchmarkUtils.hpp"
#include <iostream>
#include <vector>
#include <chrono>
#include <thread>
#include <atomic>

namespace scheduler {
namespace benchmark {

void runSubmission(const CommandLineParser& parser) {
    std::vector<int> producers_list = parser.getIntList("producers", {1, 2, 4, 8, 16});
    int tasks_per_producer = parser.getInt("tasks", 2000);
    int workers = parser.getInt("workers", 4);

    std::cout << "\n=== CONCURRENT SUBMISSION BENCHMARK ===" << std::endl;
    std::cout << "producers,workers,total_tasks,runtime_ms,submission_throughput_tasks_sec" << std::endl;

    for (int producers : producers_list) {
        auto start = std::chrono::steady_clock::now();
        int total_tasks = producers * tasks_per_producer;

        {
            Scheduler scheduler(workers);
            std::vector<std::thread> prod_threads;
            prod_threads.reserve(producers);

            for (int p = 0; p < producers; ++p) {
                prod_threads.emplace_back([&scheduler, tasks_per_producer]() {
                    std::vector<TaskHandle<void>> handles;
                    handles.reserve(tasks_per_producer);
                    for (int i = 0; i < tasks_per_producer; ++i) {
                        handles.push_back(scheduler.submit([]() {
                            // Small mock work
                            volatile int x = 0;
                            for (int j = 0; j < 100; ++j) x += j;
                        }));
                    }
                    for (auto& h : handles) {
                        h.wait();
                    }
                });
            }

            for (auto& t : prod_threads) {
                t.join();
            }
        }
        auto end = std::chrono::steady_clock::now();
        double duration_ms = std::chrono::duration<double, std::milli>(end - start).count();
        double throughput = total_tasks / (duration_ms / 1000.0);

        std::cout << producers << ","
                  << workers << ","
                  << total_tasks << ","
                  << duration_ms << ","
                  << throughput << std::endl;
    }
}

} // namespace benchmark
} // namespace scheduler

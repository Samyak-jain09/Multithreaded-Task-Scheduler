#include "../include/scheduler/Scheduler.hpp"
#include <iostream>
#include <vector>
#include <chrono>
#include <iomanip>

using namespace scheduler;

void runBenchmark(size_t num_workers, int num_tasks) {
    auto start_time = std::chrono::steady_clock::now();

    {
        Scheduler scheduler(num_workers);
        std::vector<TaskHandle<void>> handles;
        handles.reserve(num_tasks);

        for (int i = 0; i < num_tasks; ++i) {
            handles.push_back(scheduler.submit([]() {
                volatile int x = 0;
                for (int j = 0; j < 1000; ++j) {
                    x += j;
                }
            }));
        }

        // Wait for all tasks to finish
        for (auto& handle : handles) {
            handle.wait();
        }
    } // Scheduler is destroyed

    auto end_time = std::chrono::steady_clock::now();
    auto total_duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);

    double seconds = total_duration.count() / 1000.0;
    double throughput = num_tasks / seconds;

    std::cout << std::setw(10) << num_workers
              << std::setw(15) << total_duration.count() << " ms"
              << std::setw(20) << std::fixed << std::setprecision(2) << throughput << " tasks/sec"
              << std::endl;
}

int main() {
    const int num_tasks = 50000;
    std::cout << "Benchmarking Task Scheduler (50,000 tasks per run):\n" << std::endl;
    std::cout << std::setw(10) << "Workers"
              << std::setw(18) << "Total Time"
              << std::setw(20) << "Throughput"
              << std::endl;
    std::cout << "--------------------------------------------------------" << std::endl;

    runBenchmark(1, num_tasks);
    runBenchmark(2, num_tasks);
    runBenchmark(4, num_tasks);
    runBenchmark(8, num_tasks);
    runBenchmark(16, num_tasks);

    return 0;
}

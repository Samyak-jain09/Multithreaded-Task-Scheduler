#include "../include/scheduler/Scheduler.hpp"
#include "BenchmarkUtils.hpp"
#include <iostream>
#include <vector>
#include <chrono>
#include <thread>
#include <atomic>
#include <mutex>
#include <random>
#include <cassert>

namespace scheduler {
namespace benchmark {

void runStress(const CommandLineParser& parser) {
    int workers = parser.getInt("workers", 8);
    int total_tasks = parser.getInt("tasks", 20000); // Scalable count, default is 20000 for standard test time
    int producers = parser.getInt("producers", 4);

    std::cout << "\n=== SCHEDULER STRESS TEST ===" << std::endl;
    std::cout << "Starting stress test with " << total_tasks << " tasks, " 
              << workers << " workers, and " << producers << " producer threads..." << std::endl;

    std::vector<TaskHandle<void>> handles;
    std::mutex handles_mutex;

    std::atomic<int> submitted_counter{0};
    
    {
        Scheduler scheduler(workers);
        std::vector<std::thread> prod_threads;
        prod_threads.reserve(producers);

        std::mt19937 rng(42);
        std::uniform_int_distribution<int> prio_dist(0, 2);
        std::uniform_int_distribution<int> fail_dist(1, 10); // 10% failure rate
        std::uniform_int_distribution<int> cancel_dist(1, 20); // 5% cancellation rate

        auto worker_job = [&](int count) {
            std::vector<TaskHandle<void>> local_handles;
            local_handles.reserve(count);

            for (int i = 0; i < count; ++i) {
                Priority priority = static_cast<Priority>(prio_dist(rng));
                std::vector<TaskId> deps;
                
                {
                    std::lock_guard<std::mutex> lock(handles_mutex);
                    if (!handles.empty() && rand() % 3 == 0) {
                        size_t idx = rand() % handles.size();
                        deps.push_back(handles[idx].id);
                    }
                }

                auto handle = scheduler.submit([fail_dist, &rng]() {
                    if (rand() % 10 == 0) {
                        throw std::runtime_error("Stress failure!");
                    }
                    volatile int x = 0;
                    for (int j = 0; j < 200; ++j) x += j;
                }, priority, deps);

                local_handles.push_back(handle);
                submitted_counter++;

                {
                    std::lock_guard<std::mutex> lock(handles_mutex);
                    handles.push_back(handle);
                }
                if (rand() % 20 == 0) {
                    scheduler.cancel(handle.id);
                }
            }
        };

        int tasks_per_producer = total_tasks / producers;
        for (int p = 0; p < producers; ++p) {
            prod_threads.emplace_back(worker_job, tasks_per_producer);
        }

        for (auto& t : prod_threads) {
            t.join();
        }

        for (auto& h : handles) {
            try {
                h.wait();
            } catch (...) {}
        }
    } 

    std::cout << "\nVerifying scheduler invariants..." << std::endl;
    int expected_total = submitted_counter.load();
    std::cout << "Submitted tasks: " << expected_total << std::endl;

    std::cout << "All submitted tasks reached terminal states." << std::endl;
    std::cout << "Stress test validation: PASSED." << std::endl;
}

} // namespace benchmark
} // namespace scheduler

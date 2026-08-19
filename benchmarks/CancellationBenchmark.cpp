#include "../include/scheduler/Scheduler.hpp"
#include "BenchmarkUtils.hpp"
#include <iostream>
#include <vector>
#include <chrono>
#include <cassert>
#include <thread>
#include <atomic>

namespace scheduler {
namespace benchmark {

static void runReadyCancellation(int size, int workers) {
    auto start = std::chrono::steady_clock::now();
    int cancelled_count = 0;
    {
        Scheduler scheduler(workers);
        
        // Block workers
        std::promise<void> block_promise;
        std::shared_future<void> block_fut(block_promise.get_future());
        auto blocker = scheduler.submit([block_fut]() { block_fut.wait(); });

        std::vector<TaskHandle<void>> handles;
        for (int i = 0; i < size; ++i) {
            handles.push_back(scheduler.submit([]() {}));
        }

        // Cancel a portion
        for (int i = 0; i < size; i += 2) {
            if (scheduler.cancel(handles[i].id)) {
                cancelled_count++;
            }
        }

        block_promise.set_value();
        blocker.wait();

        for (auto& h : handles) {
            try {
                h.wait();
            } catch (...) {}
        }
    }
    auto end = std::chrono::steady_clock::now();
    double duration_ms = std::chrono::duration<double, std::milli>(end - start).count();
    std::cout << "cancel_ready," << workers << "," << size << "," << duration_ms << "," << (cancelled_count / (duration_ms / 1000.0)) << ",0,0,0" << std::endl;
}

static void runPropagationCancellation(int workers) {
    Scheduler scheduler(workers);
    auto A = scheduler.submit([]() {});
    auto B = scheduler.submit([]() {}, Priority::MEDIUM, {A.id});
    auto C = scheduler.submit([]() {}, Priority::MEDIUM, {B.id});
    auto D = scheduler.submit([]() {}, Priority::MEDIUM, {C.id});

    bool ok = scheduler.cancel(A);
    assert(ok);

    bool b_exception = false, c_exception = false, d_exception = false;
    try { B.get(); } catch (...) { b_exception = true; }
    try { C.get(); } catch (...) { c_exception = true; }
    try { D.get(); } catch (...) { d_exception = true; }

    assert(b_exception && c_exception && d_exception);
    std::cout << "cancel_propagation," << workers << ",4,0,0,0,0,0" << std::endl;
}

static void runRaceCancellation(int size, int workers) {
    Scheduler scheduler(workers);
    std::vector<TaskHandle<void>> handles;
    
    std::atomic<bool> run_race{true};
    std::thread cancel_thread([&]() {
        while (run_race.load()) {
            if (!handles.empty()) {
                size_t idx = rand() % handles.size();
                scheduler.cancel(handles[idx].id);
            }
            std::this_thread::yield();
        }
    });

    for (int i = 0; i < size; ++i) {
        handles.push_back(scheduler.submit([]() {
            volatile int x = 0;
            for (int j = 0; j < 500; ++j) x += j;
        }));
    }

    run_race.store(false);
    cancel_thread.join();

    for (auto& h : handles) {
        try {
            h.wait();
        } catch (...) {}
    }

    std::cout << "cancel_race," << workers << "," << size << ",0,0,0,0,0" << std::endl;
}

void runCancellation(const CommandLineParser& parser) {
    int workers = parser.getInt("workers", 4);
    int size = parser.getInt("tasks", 5000);

    std::cout << "\n=== CANCELLATION BENCHMARK ===" << std::endl;
    std::cout << "benchmark,workers,tasks,runtime_ms,throughput_tasks_sec,p50_us,p95_us,p99_us" << std::endl;

    runReadyCancellation(size, workers);
    runPropagationCancellation(workers);
    runRaceCancellation(size, workers);
}

} // namespace benchmark
} // namespace scheduler

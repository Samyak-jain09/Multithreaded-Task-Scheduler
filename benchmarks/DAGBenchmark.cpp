#include "../include/scheduler/Scheduler.hpp"
#include "BenchmarkUtils.hpp"
#include <iostream>
#include <vector>
#include <chrono>
#include <random>
#include <cassert>
#include <atomic>

namespace scheduler {
namespace benchmark {

// Linear Chain: A -> B -> C -> ... -> N
static void runLinearChain(int size, int workers) {
    Scheduler scheduler(workers);
    
    std::promise<void> block_promise;
    std::shared_future<void> block_fut(block_promise.get_future());
    auto blocker = scheduler.submit([block_fut]() { block_fut.wait(); });

    auto construct_start = std::chrono::steady_clock::now();
    std::vector<TaskHandle<void>> handles;
    handles.reserve(size);

    for (int i = 0; i < size; ++i) {
        std::vector<TaskId> deps;
        if (i > 0) {
            deps.push_back(handles[i - 1].id);
        }
        handles.push_back(scheduler.submit([]() {}, Priority::MEDIUM, deps));
    }
    auto construct_end = std::chrono::steady_clock::now();
    double construct_ms = std::chrono::duration<double, std::milli>(construct_end - construct_start).count();

    auto run_start = std::chrono::steady_clock::now();
    block_promise.set_value();
    blocker.wait();
    handles.back().wait();
    auto run_end = std::chrono::steady_clock::now();
    double run_ms = std::chrono::duration<double, std::milli>(run_end - run_start).count();

    std::cout << "linear_chain," << size << "," << construct_ms << " ms," << run_ms << " ms" << std::endl;
}

// Wide DAG: One parent, many children
static void runWideDAG(int size, int workers) {
    Scheduler scheduler(workers);

    std::promise<void> block_promise;
    std::shared_future<void> block_fut(block_promise.get_future());
    auto blocker = scheduler.submit([block_fut]() { block_fut.wait(); });

    auto root = scheduler.submit([]() {});

    auto construct_start = std::chrono::steady_clock::now();
    std::vector<TaskHandle<void>> children;
    children.reserve(size - 1);
    for (int i = 0; i < size - 1; ++i) {
        children.push_back(scheduler.submit([]() {}, Priority::MEDIUM, {root.id}));
    }
    auto construct_end = std::chrono::steady_clock::now();
    double construct_ms = std::chrono::duration<double, std::milli>(construct_end - construct_start).count();

    auto run_start = std::chrono::steady_clock::now();
    block_promise.set_value();
    blocker.wait();
    
    for (auto& child : children) {
        child.wait();
    }
    auto run_end = std::chrono::steady_clock::now();
    double run_ms = std::chrono::duration<double, std::milli>(run_end - run_start).count();

    std::cout << "wide_dag," << size << "," << construct_ms << " ms," << run_ms << " ms" << std::endl;
}

// Diamond DAG: Repeated diamond structures.
static void runDiamondDAG(int repetitions, int workers) {
    int size = repetitions * 4;
    Scheduler scheduler(workers);

    std::atomic<int> d_execution_counter{0};
    TaskId prev_id = 0;

    auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < repetitions; ++i) {
        std::vector<TaskId> top_deps;
        if (prev_id != 0) top_deps.push_back(prev_id);

        auto top = scheduler.submit([]() {}, Priority::MEDIUM, top_deps);
        auto left = scheduler.submit([]() {
            volatile int x = 0; for(int j=0; j<500; ++j) x += j;
        }, Priority::MEDIUM, {top.id});
        
        auto right = scheduler.submit([]() {
            volatile int x = 0; for(int j=0; j<500; ++j) x += j;
        }, Priority::MEDIUM, {top.id});
        
        auto bottom = scheduler.submit([&d_execution_counter]() {
            d_execution_counter++;
        }, Priority::MEDIUM, {left.id, right.id});

        prev_id = bottom.id;
    }

    auto last_task = scheduler.submit([]() {}, Priority::MEDIUM, {prev_id});
    last_task.wait();
    auto end = std::chrono::steady_clock::now();
    double total_ms = std::chrono::duration<double, std::milli>(end - start).count();

    assert(d_execution_counter.load() == repetitions);

    std::cout << "diamond_dag," << size << ",verified_once_each_run," << total_ms << " ms" << std::endl;
}

// Large random DAG
static void runRandomDAG(int size, int edges_count, int workers) {
    Scheduler scheduler(workers);

    std::promise<void> block_promise;
    std::shared_future<void> block_fut(block_promise.get_future());
    auto blocker = scheduler.submit([block_fut]() { block_fut.wait(); });

    auto construct_start = std::chrono::steady_clock::now();
    std::vector<TaskHandle<void>> handles;
    handles.reserve(size);

    for (int i = 0; i < size; ++i) {
        handles.push_back(scheduler.submit([]() {}));
    }

    std::mt19937 rng(42);
    std::uniform_int_distribution<int> dist;
    int added_edges = 0;
    while (added_edges < edges_count) {
        int idx1 = dist(rng) % size;
        int idx2 = dist(rng) % size;
        if (idx1 == idx2) continue;

        int parent = std::min(idx1, idx2);
        int child = std::max(idx1, idx2);

        if (scheduler.addDependency(handles[child].id, handles[parent].id)) {
            added_edges++;
        }
    }
    auto construct_end = std::chrono::steady_clock::now();
    double construct_ms = std::chrono::duration<double, std::milli>(construct_end - construct_start).count();

    auto run_start = std::chrono::steady_clock::now();
    block_promise.set_value();
    blocker.wait();

    std::vector<TaskId> final_deps;
    for (const auto& h : handles) final_deps.push_back(h.id);
    auto sink = scheduler.submit([]() {}, Priority::MEDIUM, final_deps);
    sink.wait();
    auto run_end = std::chrono::steady_clock::now();
    double run_ms = std::chrono::duration<double, std::milli>(run_end - run_start).count();

    std::cout << "random_dag," << size << "," << construct_ms << " ms," << run_ms << " ms (edges: " << added_edges << ")" << std::endl;
}

void runDAG(const CommandLineParser& parser) {
    int workers = parser.getInt("workers", 4);
    int size = parser.getInt("tasks", 2000);

    std::cout << "\n=== DAG SCALABILITY BENCHMARK ===" << std::endl;
    std::cout << "topology,tasks,construction_time,execution_time" << std::endl;

    runLinearChain(size, workers);
    runWideDAG(size, workers);
    runDiamondDAG(size / 4, workers);
    runRandomDAG(size, size * 2, workers);
}

} // namespace benchmark
} // namespace scheduler

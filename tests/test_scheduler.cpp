#include "../include/scheduler/Scheduler.hpp"
#include <iostream>
#include <cassert>
#include <vector>
#include <chrono>
#include <thread>
#include <atomic>
#include <mutex>
#include <stdexcept>

using namespace scheduler;

void runTest(const std::string& name, std::function<void()> testFunc) {
    std::cout << "[RUNNING] " << name << "..." << std::endl;
    try {
        testFunc();
        std::cout << "[PASSED]  " << name << "\n" << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "[FAILED]  " << name << " with exception: " << e.what() << "\n" << std::endl;
        std::exit(1);
    } catch (...) {
        std::cerr << "[FAILED]  " << name << " with unknown exception\n" << std::endl;
        std::exit(1);
    }
}

void testBasicExecution() {
    Scheduler scheduler(4);
    std::atomic<int> counter{0};
    std::vector<std::shared_future<void>> futures;

    const int num_tasks = 100;
    for (int i = 0; i < num_tasks; ++i) {
        auto handle = scheduler.submit([&counter]() {
            counter++;
        });
        futures.push_back(handle.future);
    }

    for (auto& f : futures) {
        f.wait();
    }

    assert(counter.load() == num_tasks);
    
    const auto& stats = scheduler.getStatistics();
    while (stats.getCompleted() < num_tasks) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    assert(stats.getSubmitted() == num_tasks);
    assert(stats.getCompleted() == num_tasks);
    assert(stats.getFailed() == 0);
    assert(stats.getCancelled() == 0);
    assert(stats.getCurrentlyRunning() == 0);
    assert(stats.getCurrentlyQueued() == 0);
}

void testPriorityScheduling() {
    Scheduler scheduler(1);
    
    std::mutex vector_mutex;
    std::vector<std::string> execution_order;
    
    std::promise<void> start_promise;
    std::shared_future<void> start_fut(start_promise.get_future());
    
    auto block_handle = scheduler.submit([start_fut]() {
        start_fut.wait();
    }, Priority::HIGH);

    auto low_handle = scheduler.submit([&]() {
        std::lock_guard<std::mutex> lock(vector_mutex);
        execution_order.push_back("LOW");
    }, Priority::LOW);

    auto high_handle = scheduler.submit([&]() {
        std::lock_guard<std::mutex> lock(vector_mutex);
        execution_order.push_back("HIGH");
    }, Priority::HIGH);

    auto med_handle = scheduler.submit([&]() {
        std::lock_guard<std::mutex> lock(vector_mutex);
        execution_order.push_back("MEDIUM");
    }, Priority::MEDIUM);

    start_promise.set_value();
    
    block_handle.wait();
    high_handle.wait();
    med_handle.wait();
    low_handle.wait();

    std::lock_guard<std::mutex> lock(vector_mutex);
    assert(execution_order.size() == 3);
    assert(execution_order[0] == "HIGH");
    assert(execution_order[1] == "MEDIUM");
    assert(execution_order[2] == "LOW");
}

void testDAGDependencies() {
    Scheduler scheduler(4);
    
    std::atomic<bool> a_done{false};
    std::atomic<bool> b_done{false};
    std::atomic<bool> c_done{false};

    auto A = scheduler.submit([&a_done]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        a_done = true;
    });

    auto B = scheduler.submit([&b_done]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        b_done = true;
    });

    // Pass dependencies directly in submit to prevent race conditions
    auto C = scheduler.submit([&]() {
        assert(a_done.load() == true);
        assert(b_done.load() == true);
        c_done = true;
    }, Priority::MEDIUM, {A.id, B.id});

    C.wait();
    assert(c_done.load() == true);
}

void testCancellation() {
    Scheduler scheduler(1);
    
    std::promise<void> block_promise;
    std::shared_future<void> block_fut(block_promise.get_future());
    auto block = scheduler.submit([block_fut]() { block_fut.wait(); });

    auto A = scheduler.submit([]() {});
    // Pass dependency directly in submit
    auto B = scheduler.submit([]() {}, Priority::MEDIUM, {A.id});

    bool cancelled = scheduler.cancel(A);
    assert(cancelled);

    block_promise.set_value();
    block.wait();

    // B should also have failed/blocked and thrown an exception
    bool exception_thrown = false;
    try {
        B.get();
    } catch (const std::exception& e) {
        exception_thrown = true;
    }
    assert(exception_thrown);

    const auto& stats = scheduler.getStatistics();
    while (stats.getBlocked() < 1) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    assert(stats.getCancelled() == 1);
    assert(stats.getBlocked() == 1);
    assert(stats.getCompleted() == 1);
}

void testFailureBlockedPropagation() {
    Scheduler scheduler(4);

    auto A = scheduler.submit([]() {
        throw std::runtime_error("Task A failed!");
    });

    // Pass dependency directly in submit
    auto B = scheduler.submit([]() {}, Priority::MEDIUM, {A.id});

    bool exception_thrown = false;
    try {
        B.get();
    } catch (const std::exception& e) {
        exception_thrown = true;
    }
    assert(exception_thrown);

    const auto& stats = scheduler.getStatistics();
    while (stats.getFailed() < 1 || stats.getBlocked() < 1) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    assert(stats.getFailed() == 1);
    assert(stats.getBlocked() == 1);
}

void testCycleDetection() {
    Scheduler scheduler(4);

    auto A = scheduler.submit([]() {});
    auto B = scheduler.submit([]() {});
    auto C = scheduler.submit([]() {});

    bool dep1 = scheduler.addDependency(B, A); // B depends on A
    bool dep2 = scheduler.addDependency(C, B); // C depends on B
    assert(dep1);
    assert(dep2);

    // Creating cycle: A depends on C (A -> B -> C -> A)
    bool dep3 = scheduler.addDependency(A, C);
    assert(!dep3); // Should fail/reject cycle

    // Self dependency
    bool dep4 = scheduler.addDependency(A, A);
    assert(!dep4);
}

void testStressTest() {
    Scheduler scheduler(8);
    const int num_tasks = 2000;
    std::vector<TaskHandle<void>> handles;
    std::atomic<int> exec_counter{0};

    for (int i = 0; i < num_tasks; ++i) {
        auto handle = scheduler.submit([&exec_counter]() {
            exec_counter++;
        });
        handles.push_back(handle);
    }

    // Interlink them randomly
    for (int i = 1; i < num_tasks; ++i) {
        // Child depends on i-1
        scheduler.addDependency(handles[i].id, handles[i-1].id);
    }

    // Wait for the final task
    handles.back().wait();
    assert(exec_counter.load() == num_tasks);
}

int main() {
    runTest("Basic Execution", testBasicExecution);
    runTest("Priority Scheduling", testPriorityScheduling);
    runTest("DAG Dependencies", testDAGDependencies);
    runTest("Cancellation", testCancellation);
    runTest("Failure & Blocked Propagation", testFailureBlockedPropagation);
    runTest("Cycle Detection", testCycleDetection);
    runTest("Stress Test", testStressTest);

    std::cout << "ALL TESTS PASSED!" << std::endl;
    return 0;
}

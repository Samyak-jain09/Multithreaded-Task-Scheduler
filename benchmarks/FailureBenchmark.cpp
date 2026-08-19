#include "../include/scheduler/Scheduler.hpp"
#include "BenchmarkUtils.hpp"
#include <iostream>
#include <vector>
#include <chrono>
#include <cassert>
#include <stdexcept>

namespace scheduler {
namespace benchmark {

static void runFailureChain(int workers) {
    Scheduler scheduler(workers);
    auto A = scheduler.submit([]() {
        throw std::runtime_error("Failure in A!");
    });
    auto B = scheduler.submit([]() {}, Priority::MEDIUM, {A.id});
    auto C = scheduler.submit([]() {}, Priority::MEDIUM, {B.id});
    auto D = scheduler.submit([]() {}, Priority::MEDIUM, {C.id});

    bool b_exception = false, c_exception = false, d_exception = false;
    try { B.get(); } catch (...) { b_exception = true; }
    try { C.get(); } catch (...) { c_exception = true; }
    try { D.get(); } catch (...) { d_exception = true; }

    assert(b_exception && c_exception && d_exception);
    std::cout << "failure_chain," << workers << ",4,0,0,0,0,0" << std::endl;
}

static void runFailureDiamond(int workers) {
    Scheduler scheduler(workers);
    
    auto A = scheduler.submit([]() {});
    
    auto B = scheduler.submit([]() {
        throw std::runtime_error("Failure in B!");
    }, Priority::MEDIUM, {A.id});

    auto C = scheduler.submit([]() {
    }, Priority::MEDIUM, {A.id});

    auto D = scheduler.submit([]() {}, Priority::MEDIUM, {B.id, C.id});

    bool d_exception = false;
    try {
        D.get();
    } catch (...) {
        d_exception = true;
    }

    assert(d_exception);
    std::cout << "failure_diamond," << workers << ",4,0,0,0,0,0" << std::endl;
}

void runFailure(const CommandLineParser& parser) {
    int workers = parser.getInt("workers", 4);

    std::cout << "\n=== FAILURE BENCHMARK ===" << std::endl;
    std::cout << "benchmark,workers,tasks,runtime_ms,throughput_tasks_sec,p50_us,p95_us,p99_us" << std::endl;

    runFailureChain(workers);
    runFailureDiamond(workers);
    std::cout << "Failure propagation validation: PASSED." << std::endl;
}

} // namespace benchmark
} // namespace scheduler

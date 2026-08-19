#include "../include/scheduler/Scheduler.hpp"
#include "BenchmarkUtils.hpp"
#include <iostream>

namespace scheduler {
namespace benchmark {

void runStatistics(const CommandLineParser& parser) {
    std::cout << "\n=== STATISTICS OVERHEAD BENCHMARK ===" << std::endl;
    std::cout << "[INFO] Telemetry statistics are built-in and always enabled." << std::endl;
    std::cout << "[INFO] To measure statistics overhead, a future configuration option (such as a compile-time " << std::endl;
    std::cout << "       preprocessor flag `#define DISABLE_TELEMETRY` or a configuration parameter in " << std::endl;
    std::cout << "       the Scheduler constructor) is required." << std::endl;
    std::cout << "benchmark,workers,tasks,runtime_ms,overhead_percent" << std::endl;
    std::cout << "statistics_overhead,0,0,0.0,0.0" << std::endl;
}

} // namespace benchmark
} // namespace scheduler

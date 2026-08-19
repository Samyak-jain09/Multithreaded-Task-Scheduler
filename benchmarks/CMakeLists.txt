find_package(Threads REQUIRED)

set(BENCHMARK_SOURCES
    benchmark_main.cpp
    ThroughputBenchmark.cpp
    ScalabilityBenchmark.cpp
    TaskGranularityBenchmark.cpp
    PriorityBenchmark.cpp
    AgingBenchmark.cpp
    DAGBenchmark.cpp
    CancellationBenchmark.cpp
    FailureBenchmark.cpp
    SubmissionBenchmark.cpp
    StatisticsBenchmark.cpp
    StressTest.cpp
)

add_executable(scheduler_bench ${BENCHMARK_SOURCES})
target_link_libraries(scheduler_bench PRIVATE scheduler Threads::Threads)

add_executable(scheduler_compare_vs_plain compare_vs_plain.cpp)
target_link_libraries(scheduler_compare_vs_plain PRIVATE scheduler Threads::Threads)

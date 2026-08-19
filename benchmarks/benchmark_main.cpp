#include "BenchmarkUtils.hpp"
#include <iostream>
#include <string>

namespace scheduler {
namespace benchmark {
    void runThroughput(const CommandLineParser& parser);
    void runScalability(const CommandLineParser& parser);
    void runGranularity(const CommandLineParser& parser);
    void runPriority(const CommandLineParser& parser);
    void runAging(const CommandLineParser& parser);
    void runDAG(const CommandLineParser& parser);
    void runCancellation(const CommandLineParser& parser);
    void runFailure(const CommandLineParser& parser);
    void runSubmission(const CommandLineParser& parser);
    void runStatistics(const CommandLineParser& parser);
    void runStress(const CommandLineParser& parser);
}
}

int main(int argc, char* argv[]) {
    scheduler::benchmark::CommandLineParser parser(argc, argv);
    const auto& positional = parser.getPositional();

    if (positional.empty()) {
        std::cerr << "Usage: ./scheduler_bench [benchmark_name | all] [options]\n\n"
                  << "Available benchmarks:\n"
                  << "  throughput     Measure raw tasks/sec throughput\n"
                  << "  scalability    Verify parallel execution speedup\n"
                  << "  granularity    Determine minimum task execution size overhead\n"
                  << "  priority       Verify HIGH > MEDIUM > LOW scheduling order\n"
                  << "  aging          Evaluate priority starvation avoidance\n"
                  << "  dag            Measure chain, wide, and diamond DAG latency\n"
                  << "  cancellation   Measure task cancellation propagation\n"
                  << "  failure        Verify cascade BLOCKED propagation on failure\n"
                  << "  submission     Measure concurrent submission scalability\n"
                  << "  statistics     Log telemetry overhead details\n"
                  << "  stress         Execute full mixed stress test validation\n"
                  << "  all            Run all benchmarks sequentially\n"
                  << std::endl;
        return 1;
    }

    std::string mode = positional[0];

    try {
        if (mode == "throughput" || mode == "all") {
            scheduler::benchmark::runThroughput(parser);
        }
        if (mode == "scalability" || mode == "all") {
            scheduler::benchmark::runScalability(parser);
        }
        if (mode == "granularity" || mode == "all") {
            scheduler::benchmark::runGranularity(parser);
        }
        if (mode == "priority" || mode == "all") {
            scheduler::benchmark::runPriority(parser);
        }
        if (mode == "aging" || mode == "all") {
            scheduler::benchmark::runAging(parser);
        }
        if (mode == "dag" || mode == "all") {
            scheduler::benchmark::runDAG(parser);
        }
        if (mode == "cancellation" || mode == "all") {
            scheduler::benchmark::runCancellation(parser);
        }
        if (mode == "failure" || mode == "all") {
            scheduler::benchmark::runFailure(parser);
        }
        if (mode == "submission" || mode == "all") {
            scheduler::benchmark::runSubmission(parser);
        }
        if (mode == "statistics" || mode == "all") {
            scheduler::benchmark::runStatistics(parser);
        }
        if (mode == "stress" || mode == "all") {
            scheduler::benchmark::runStress(parser);
        }
    } catch (const std::exception& e) {
        std::cerr << "Benchmark error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}

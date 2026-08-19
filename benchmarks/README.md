# C++17 Task Scheduler Benchmarking & Stress Test Suite

This directory contains the modular benchmark and correctness validation framework for the Multithreaded Task Scheduler library.

---

## 1. How to Build the Benchmark Suite

Use the root CMake build to compile the `scheduler_bench` executable:

```bash
mkdir -p build && cd build
cmake ..
make -j$(nproc)
```

This generates the unified executable `./build/benchmarks/scheduler_bench`.

---

## 2. Command Line Usage

Run any individual benchmark or execute all of them sequentially:

```bash
./build/benchmarks/scheduler_bench [benchmark_name | all] [options]
```

### Supported Benchmarks

| Command | Description | Configurable Options |
|:---|:---|:---|
| `throughput` | Raw execution throughput scaling. | `--workers 1,2,4`, `--tasks 100000`, `--iterations 3` |
| `scalability` | Multicore parallel scaling speedup. | `--workers 1,2,4,8,16`, `--tasks 5000`, `--iterations 3` |
| `granularity` | Scheduler overhead per task duration (1us to 100ms). | `--workers 4`, `--tasks 5000`, `--iterations 3` |
| `priority` | Verifies priority queue ordering correctness. | `--workers 2`, `--tasks 500` (per priority level) |
| `aging` | Compares low-priority wait times with/without aging. | `--workers 2`, `--high-tasks 5000`, `--low-tasks 100`, `--aging-factor 0.5` |
| `dag` | Measures overhead for chain, wide, and diamond DAGs. | `--workers 4`, `--tasks 2000` |
| `cancellation` | Verifies queue cancellation and BLOCKED cascading. | `--workers 4`, `--tasks 5000` |
| `failure` | Verifies exception and BLOCKED propagation. | `--workers 4` |
| `submission` | Tests concurrent submissions from multiple threads. | `--producers 1,2,4,8`, `--tasks 2000`, `--workers 4` |
| `statistics` | Documents telemetry stats overhead. | None |
| `stress` | Heavy randomized multi-producer validation stress test. | `--tasks 20000`, `--workers 8`, `--producers 4` |
| `all` | Sequentially executes all of the above tests. | None |

---

## 3. Metrics and Machine-Readable Outputs

Format

```text
benchmark,workers,tasks,runtime_ms,throughput_tasks_sec,p50_us,p95_us,p99_us
```

### Key Metrics to Analyze:
1.  **Throughput**: Higher is better. Reflects scheduling efficiency.
2.  **Wait Latencies ($P_{50}$, $P_{95}$, $P_{99}$)**: Tracks distribution wait times in queue. Shows starvation prevention in action.
3.  **Speedup & Efficiency**:
    *   $\text{Speedup}(N) = \text{Runtime}(1) / \text{Runtime}(N)$
    *   $\text{Efficiency}(N) = \text{Speedup}(N) / N$
4.  **Task Granularity Threshold**: Represents the task duration where parallel execution efficiency remains $>90\%$ (i.e. where task workload computation significantly exceeds scheduling lock contention overhead).

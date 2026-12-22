# Member 2 performance evidence (Banker's Avoidance)

The Banker benchmark (`member2_bankers/src/banker_benchmark.cpp`) runs **seeded synthetic workloads**, so the same build always measures the same states:

- `processes` series: the six required sizes (5,3) (10,5) (25,10) (50,20) (100,30) (200,50).
- `resources` series: 50 processes with 3, 5, 10, 20, 30 and 50 resource types (isolates the effect of resource count).

Each workload runs a safety check on a random valid state, then one request per process. About one request in five asks for more than its Need. Every request runs on a copy of the state. The benchmark measures safety-check time, request time, safety checks, grants, denials, unsafe states and rollbacks, averaged over 5 repetitions.

How to run:
- **GUI:** Banker's Avoidance → **Run benchmark**. Charts are drawn, and the CSV is saved to `~/deadlock_studio_results/banker_benchmark_<date>.csv`.
- **Command line:** `build/banker_benchmark <output.csv>`. It is also a ctest and fails if any path (grant, denial, unsafe, rollback) is not reached.

`banker_benchmark_wsl_ubuntu24.csv` was measured on WSL2 Ubuntu 24.04, g++ 13.3, Debug build. Times depend on the machine; the counts do not.

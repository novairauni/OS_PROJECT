// Command-line Banker benchmark (D15). Prints CSV and, with a path argument, saves it there.
// Also used as a ctest: it fails if the workloads do not reach grants, denials, unsafe states and rollbacks.
#include "banker_benchmark.h"
#include <fstream>
#include <iostream>
int main(int argc, char** argv) {
    using namespace ds::banker;
    // Determinism: the same seed must give the same state.
    const auto a = makeBenchmarkState(25, 10, 42), b = makeBenchmarkState(25, 10, 42);
    std::string error;
    if (a.allocation != b.allocation || a.maximum != b.maximum || !validate(a, error)) {
        std::cerr << "Benchmark state is not deterministic or not valid: " << error << '\n';
        return 1;
    }
    const auto rows = runStandardBenchmark(5);
    double grants = 0, denials = 0, unsafe = 0, rollbacks = 0;
    for (const auto& r : rows) { grants += r.grants; denials += r.denials; unsafe += r.unsafeStates; rollbacks += r.rollbacks; }
    const std::string csv = benchmarkCsv(rows);
    std::cout << csv;
    if (argc > 1) {
        std::ofstream file(argv[1]);
        file << csv;
        if (!file) { std::cerr << "Could not write " << argv[1] << '\n'; return 1; }
    }
    if (grants <= 0 || denials <= 0 || unsafe <= 0 || rollbacks <= 0) {
        std::cerr << "Workloads did not cover every path (grants/denials/unsafe/rollbacks).\n";
        return 1;
    }
    return 0;
}

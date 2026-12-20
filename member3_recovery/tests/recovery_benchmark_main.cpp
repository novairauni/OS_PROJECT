// Command-line victim-selection benchmark. Prints CSV and, with a path argument, saves it there.
// Also used as a ctest: the generated incidents must be valid and both strategies must agree with selectVictims().
#include "recovery_benchmark.h"
#include "recovery_validator.h"
#include "victim_selector.h"
#include <fstream>
#include <iostream>
int main(int argc, char** argv) {
    using namespace ds::recovery;
    for (const int n : {2, 25, 200}) {
        const Input in = makeSelectionBenchmarkInput(n, 7u);
        std::string error;
        if (!validateInput(in, error)) { std::cerr << "Invalid benchmark incident: " << error << '\n'; return 1; }
        const auto both = selectVictims(in);
        if (both.minimumCostVictim != selectMinimumCostVictim(in) || both.maximumEfficiencyVictim != selectMaximumReleaseVictim(in) || both.minimumCostVictim < 1) {
            std::cerr << "A single strategy does not match the combined selection for " << n << " processes.\n";
            return 1;
        }
    }
    const std::string csv = selectionBenchmarkCsv(runSelectionBenchmark());
    std::cout << csv;
    if (argc > 1) {
        std::ofstream file(argv[1]);
        file << csv;
        if (!file) { std::cerr << "Could not write " << argv[1] << '\n'; return 1; }
    }
    return 0;
}

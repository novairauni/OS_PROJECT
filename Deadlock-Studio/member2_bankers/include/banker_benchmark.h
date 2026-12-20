#pragma once
// D15: reproducible Banker workloads for the Performance experiment (spec section 7.4, Member 2).
// Each workload is generated from a fixed seed, so the same build always measures the same states.
#include "banker_engine.h"
#include <cstdint>
#include <string>
#include <vector>

namespace ds::banker {
struct BenchmarkRow {
    std::string series;        // "processes" (resources grow with processes) or "resources" (processes fixed)
    int processes{}, resources{}, repetitions{};
    double safetyMs{};         // mean time of one safety check on the workload state
    double requestMs{};        // mean time of one resource request (including its safety check, if any)
    double safetyChecks{}, grants{}, denials{}, unsafeStates{}, rollbacks{};  // means per repetition
};
// Builds a valid, deterministic random state: Allocation <= Max <= Total, Available >= 0.
State makeBenchmarkState(int processes, int resources, std::uint32_t seed);
// Runs one workload: a safety check of the state, then one request per process
// (about one in five asks for more than its Need, to exercise denials). Every request
// runs on a copy of the state, so the workload is the same for each process.
BenchmarkRow runBenchmarkWorkload(const std::string& series, int processes, int resources, int repetitions, std::uint32_t seed);
// The six required sizes plus a resource sweep at a fixed process count.
std::vector<BenchmarkRow> runStandardBenchmark(int repetitions = 5);
std::string benchmarkCsv(const std::vector<BenchmarkRow>& rows);
}

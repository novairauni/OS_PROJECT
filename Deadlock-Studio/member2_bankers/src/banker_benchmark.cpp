#include "banker_benchmark.h"
#include <algorithm>
#include <chrono>
#include <iomanip>
#include <random>
#include <sstream>

namespace ds::banker {
State makeBenchmarkState(int p, int r, std::uint32_t seed) {
    std::mt19937 rng(seed);
    auto uniform = [&rng](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); };
    State s;
    s.version = 1;
    for (int i = 0; i < p; ++i) s.processIds.push_back(i + 1);
    for (int j = 0; j < r; ++j) s.resourceIds.push_back(j + 1);
    s.maximum.assign(p, std::vector<int>(r, 0));
    s.allocation.assign(p, std::vector<int>(r, 0));
    for (int i = 0; i < p; ++i)
        for (int j = 0; j < r; ++j) {
            s.maximum[i][j] = uniform(0, 4);
            s.allocation[i][j] = uniform(0, s.maximum[i][j]);
        }
    s.total.assign(r, 0);
    s.available.assign(r, 0);
    for (int j = 0; j < r; ++j) {
        int allocated = 0;
        for (int i = 0; i < p; ++i) allocated += s.allocation[i][j];
        s.available[j] = uniform(1, 4);  // a few free instances: some states are safe, some requests make them unsafe
        s.total[j] = allocated + s.available[j];
        for (int i = 0; i < p; ++i) s.maximum[i][j] = std::min(s.maximum[i][j], s.total[j]);
    }
    s.need.assign(p, std::vector<int>(r, 0));
    for (int i = 0; i < p; ++i)
        for (int j = 0; j < r; ++j) s.need[i][j] = s.maximum[i][j] - s.allocation[i][j];
    s.request.assign(p, std::vector<int>(r, 0));
    return s;
}

BenchmarkRow runBenchmarkWorkload(const std::string& series, int p, int r, int repetitions, std::uint32_t seed) {
    using Clock = std::chrono::steady_clock;
    BenchmarkRow row;
    row.series = series; row.processes = p; row.resources = r; row.repetitions = repetitions;
    double safetyTotal = 0, requestTotal = 0;
    std::size_t requests = 0, checks = 0, grants = 0, denials = 0, unsafe = 0, rollbacks = 0;
    for (int rep = 0; rep < repetitions; ++rep) {
        const State state = makeBenchmarkState(p, r, seed + static_cast<std::uint32_t>(rep) * 7919u);
        std::mt19937 rng(seed ^ (0x9e3779b9u + static_cast<std::uint32_t>(rep)));
        auto t0 = Clock::now();
        const auto safety = safetyCheck(state);
        safetyTotal += std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
        ++checks;
        if (!safety.safe) ++unsafe;
        for (int i = 0; i < p; ++i) {
            std::vector<int> request(r, 0);
            for (int j = 0; j < r; ++j)
                request[j] = std::uniform_int_distribution<int>(0, std::max(0, std::min(state.need[i][j], 2)))(rng);
            if (std::uniform_int_distribution<int>(0, 4)(rng) == 0) {  // ~20%: exceed Need on one resource
                const int j = std::uniform_int_distribution<int>(0, r - 1)(rng);
                request[j] = state.need[i][j] + 1;
            }
            if (std::all_of(request.begin(), request.end(), [](int v) { return v == 0; })) {
                const int j = std::uniform_int_distribution<int>(0, r - 1)(rng);
                request[j] = 1;  // never benchmark the zero-request no-op
            }
            State candidate = state;
            t0 = Clock::now();
            const auto result = requestResources(candidate, i + 1, request);
            requestTotal += std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
            ++requests;
            if (result.safetyRan) { ++checks; if (!result.safety.safe) ++unsafe; }
            if (result.granted) ++grants; else ++denials;
            if (result.rolledBack) ++rollbacks;
        }
    }
    const double reps = std::max(1, repetitions);
    row.safetyMs = safetyTotal / reps;
    row.requestMs = requests ? requestTotal / static_cast<double>(requests) : 0.0;
    row.safetyChecks = checks / reps; row.grants = grants / reps; row.denials = denials / reps;
    row.unsafeStates = unsafe / reps; row.rollbacks = rollbacks / reps;
    return row;
}

std::vector<BenchmarkRow> runStandardBenchmark(int repetitions) {
    std::vector<BenchmarkRow> rows;
    const int sizes[][2] = {{5, 3}, {10, 5}, {25, 10}, {50, 20}, {100, 30}, {200, 50}};
    for (const auto& s : sizes)
        rows.push_back(runBenchmarkWorkload("processes", s[0], s[1], repetitions, 1000u + static_cast<std::uint32_t>(s[0])));
    for (int r : {3, 5, 10, 20, 30, 50})  // isolate the effect of resource types: 50 processes throughout
        rows.push_back(runBenchmarkWorkload("resources", 50, r, repetitions, 2000u + static_cast<std::uint32_t>(r)));
    return rows;
}

std::string benchmarkCsv(const std::vector<BenchmarkRow>& rows) {
    std::ostringstream out;
    out << "series,processes,resources,repetitions,safety_ms,request_ms,safety_checks,grants,denials,unsafe_states,rollbacks\n";
    out << std::fixed;
    for (const auto& r : rows)
        out << r.series << ',' << r.processes << ',' << r.resources << ',' << r.repetitions << ','
            << std::setprecision(4) << r.safetyMs << ',' << r.requestMs << ',' << std::setprecision(1)
            << r.safetyChecks << ',' << r.grants << ',' << r.denials << ',' << r.unsafeStates << ',' << r.rollbacks << '\n';
    return out.str();
}
}

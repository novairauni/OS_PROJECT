#include "recovery_benchmark.h"
#include "victim_selector.h"
#include <chrono>
#include <iomanip>
#include <random>
#include <sstream>
namespace ds::recovery {
Input makeSelectionBenchmarkInput(int n, unsigned seed) {
    std::mt19937 rng(seed);
    const auto tenths = [&rng](int low, int high) { return static_cast<double>(low + static_cast<int>(rng() % static_cast<unsigned>(high - low + 1))) / 10.0; };
    Input in;
    auto& s = in.state;
    s.version = 1;
    const auto size = static_cast<std::size_t>(n);
    s.total.assign(size, 1);
    s.available.assign(size, 0);
    s.allocation.assign(size, std::vector<int>(size, 0));
    s.request = s.maximum = s.need = s.allocation;
    in.deadlock.deadlockDetected = true;
    in.deadlock.snapshotVersion = 1;
    for (std::size_t i = 0; i < size; ++i) {
        const int id = static_cast<int>(i) + 1;
        const std::size_t next = (i + 1) % size;  // Pi holds Ri and waits for R(i+1)
        s.processIds.push_back(id);
        s.resourceIds.push_back(id);
        s.allocation[i][i] = 1;
        s.request[i][next] = s.need[i][next] = 1;
        s.maximum[i][i] = s.maximum[i][next] = 1;
        in.deadlock.deadlockedProcessIds.push_back(id);
        in.deadlock.involvedResourceIds.push_back(id);
        in.profiles.push_back({id, 1 + static_cast<int>(rng() % 10u), tenths(0, 10), tenths(1, 30), tenths(1, 30)});
        ResourceInfo resource;
        resource.id = id;
        resource.name = "R" + std::to_string(id);
        resource.totalInstances = 1;
        resource.availableInstances = 0;
        resource.preemptible = rng() % 2u == 0;
        resource.releaseWeight = tenths(5, 20);
        in.resources.push_back(resource);
    }
    return in;
}

std::vector<SelectionBenchmarkRow> runSelectionBenchmark(int repetitions) {
    using Clock = std::chrono::steady_clock;
    std::vector<SelectionBenchmarkRow> rows;
    for (const int n : {2, 5, 10, 25, 50, 100, 200}) {
        const Input in = makeSelectionBenchmarkInput(n, 3000u + static_cast<unsigned>(n));
        SelectionBenchmarkRow row;
        row.deadlockedProcesses = n;
        row.repetitions = repetitions;
        double cost = 0, release = 0;
        const auto measureCost = [&] {
            const auto start = Clock::now();
            row.minimumCostVictim = selectMinimumCostVictim(in);
            cost += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        };
        const auto measureRelease = [&] {
            const auto start = Clock::now();
            row.maximumReleaseVictim = selectMaximumReleaseVictim(in);
            release += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        };
        selectVictims(in);  // warm-up, not measured
        for (int i = 0; i < repetitions; ++i) {
            // Alternate the order so that neither strategy always benefits from warm caches.
            if (i % 2 == 0) { measureCost(); measureRelease(); }
            else { measureRelease(); measureCost(); }
        }
        if (repetitions > 0) {
            row.minimumCostMs = cost / repetitions;
            row.maximumReleaseMs = release / repetitions;
        }
        rows.push_back(row);
    }
    return rows;
}

std::string selectionBenchmarkCsv(const std::vector<SelectionBenchmarkRow>& rows) {
    std::ostringstream out;
    out << "deadlocked_processes,repetitions,minimum_cost_ms,maximum_release_ms,minimum_cost_victim,maximum_release_victim\n"
        << std::fixed << std::setprecision(5);
    for (const auto& r : rows)
        out << r.deadlockedProcesses << ',' << r.repetitions << ',' << r.minimumCostMs << ',' << r.maximumReleaseMs << ','
            << r.minimumCostVictim << ',' << r.maximumReleaseVictim << '\n';
    return out.str();
}
}

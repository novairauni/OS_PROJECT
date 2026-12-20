#pragma once
#include "graph_model.h"
#include "performance_metrics.h"
#include <chrono>
#include <string>
#include <vector>

namespace ds::graph {
using DetectionMetrics = ds::PerformanceMetrics;
// Ok: the algorithm ran. InvalidGraph / NotApplicable: the request was refused and
// deadlockDetected=false must NOT be read as "no deadlock".
enum class DetectionStatus { Ok, InvalidGraph, NotApplicable };
struct CycleResult {
    DetectionStatus status{DetectionStatus::Ok};
    bool deadlockDetected{false};
    std::vector<std::string> cycleNodeKeys;          // first reconstructed cycle (closed path), for display
    std::vector<std::size_t> cycleEdgeIndices;       // edges of that first cycle
    std::vector<std::vector<std::string>> cycles;    // every cycle reconstructed by DFS (one per back edge, capped)
    std::vector<std::string> allCycleNodeKeys;       // every node lying on any cycle (cyclic SCCs)
    std::vector<std::size_t> allCycleEdgeIndices;    // every edge lying on any cycle
    std::vector<int> cycleProcessIds;                // processes lying on a cycle
    std::vector<int> processIds;                     // deadlocked processes (cycle members + holders waiting on them)
    std::vector<int> resourceIds;                    // resources lying on a cycle
    DetectionMetrics metrics;
    std::string explanation;
};
struct MatrixTraceStep {
    int processId{};
    std::vector<int> workBefore;
    std::vector<int> workAfter;
    std::vector<bool> finishAfter;
};
struct MatrixResult {
    DetectionStatus status{DetectionStatus::Ok};
    bool deadlockDetected{false};
    std::vector<int> deadlockedProcessIds;
    std::vector<int> resourceIds;
    std::vector<int> involvedResourceIds;
    std::vector<int> initialWork;
    std::vector<bool> initialFinish;
    std::vector<MatrixTraceStep> trace;
    std::vector<bool> finalFinish;
    DetectionMetrics metrics;
    std::string explanation;
};
class DeadlockDetector {
public:
    static CycleResult detectSingleInstanceCycles(const GraphModel& model);
    static MatrixResult detectMultipleInstances(const GraphModel& model);
    static bool allResourcesSingleInstance(const GraphModel& model);
};
}

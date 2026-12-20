#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace ds {
enum class ProcessState { Active, Blocked, Completed, Aborted };
enum class EdgeKind { Request, Allocation };
enum class DetectionMode { SingleInstanceRag, MultipleInstanceMatrix };

struct ProcessInfo {
    int id{};
    std::string name;
    int priority{1};
    double completedWork{};
    double restartCost{1.0};
    double importance{1.0};
    ProcessState state{ProcessState::Active};
};
struct ResourceInfo {
    int id{};
    std::string name;
    int totalInstances{1};
    int availableInstances{1};
    bool preemptible{false};
    double releaseWeight{1.0};
};
struct Edge {
    int processId{};
    int resourceId{};
    EdgeKind kind{EdgeKind::Request};
    int quantity{1};
};
struct ResourceSnapshot {
    std::vector<int> processIds, resourceIds, total, available;
    std::vector<std::vector<int>> allocation, maximum, need, request;
    std::uint64_t version{};
};
struct RecoveryReport {
    bool successful{false};
    std::vector<int> selectedVictimIds, releasedResourceIds;
    std::string strategyName, explanation;
    double elapsedMilliseconds{};
    std::uint64_t resultingSnapshotVersion{};
};
struct DeadlockReport {
    bool deadlockDetected{false};
    DetectionMode mode{DetectionMode::SingleInstanceRag};
    std::vector<int> deadlockedProcessIds, involvedResourceIds;
    std::vector<std::string> cycleNodeKeys;
    std::string explanation;
    std::uint64_t snapshotVersion{};
};
}

#pragma once
#include "common_types.h"
#include <string>
#include <vector>

namespace ds::recovery {
enum class RecoveryAction { Terminate, Preempt };
enum class RestartPolicy { PreserveProgress, RestartFromCheckpoint };
struct ProcessProfile {
    int processId{};
    int priority{1};                 // larger means more important / harder to sacrifice
    double completedWork{};         // normalized by the largest observed completed-work value
    double restartCost{1.0};         // non-negative relative restart cost
    double importance{1.0};         // non-negative relative business/OS importance
};
struct Weights {
    double priority{0.20};
    double completedWork{0.20};
    double allocatedResources{0.20};
    double restartCost{0.20};
    double importance{0.20};
};
struct Input {
    ResourceSnapshot state;
    RecoveryAction scoringAction{RecoveryAction::Terminate};
    DeadlockReport deadlock;
    std::vector<ProcessProfile> profiles;
    std::vector<ResourceInfo> resources;
    Weights weights;
    RestartPolicy restartPolicy{RestartPolicy::RestartFromCheckpoint};
};
struct VictimScore {
    int processId{};
    double minimumCost{};
    double weightedResourcesReleased{};
    double recoveryCost{};
    double efficiency{};
    std::vector<int> releasableByResource;
    std::vector<int> blockedByNonPreemptible;
    std::string explanation;
};
struct Selection {
    std::vector<VictimScore> candidates;
    int minimumCostVictim{-1};
    int maximumEfficiencyVictim{-1};
};
struct Result {
    bool successful{};
    bool resolved{};
    std::string strategy;
    std::string action;
    std::vector<int> selectedVictims;
    std::vector<int> abortedProcessIds;
    std::vector<int> preemptedProcessIds;
    std::vector<int> restartedProcessIds;
    std::vector<ProcessProfile> updatedProfiles;
    std::vector<int> releasedResourceIds;
    std::vector<int> releasedQuantities;
    std::vector<int> remainingDeadlockedProcesses;
    std::uint64_t beforeVersion{};
    std::uint64_t afterVersion{};
    double elapsedMilliseconds{};
    std::string explanation;
    ResourceSnapshot updatedState;
    Selection selection;
};

bool validateInput(const Input&, std::string& error);
Selection selectVictims(const Input&);
Result executeRecovery(const Input&, const std::vector<int>& victims, RecoveryAction,
                       const std::string& strategyName);
std::string actionName(RecoveryAction);
}

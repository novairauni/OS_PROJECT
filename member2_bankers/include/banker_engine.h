#pragma once
#include "common_types.h"
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace ds::banker {
struct SafetyStep {
    int processId{};
    std::vector<int> workBefore, need, allocation, workAfter;
    std::vector<bool> finishAfter;
};
using State = ds::ResourceSnapshot;
struct Metrics {
    double elapsedMilliseconds{};
    std::size_t safetyChecks{}, grants{}, denials{}, unsafeStates{}, rollbacks{};
    std::size_t estimatedBytes{};
};
struct SafetyResult {
    bool safe{false};
    std::vector<int> safeSequence, unfinishedProcesses;
    std::vector<std::string> unfinishedReasons;  // one line per unfinished process: which resource blocks it
    std::vector<SafetyStep> trace;
    std::vector<bool> finish;
    std::vector<int> finalWork;
    Metrics metrics;
    std::string explanation;
};
struct RequestResult {
    bool granted{false}, rolledBack{false};
    bool safetyRan{false};          // true only when the tentative-state safety algorithm actually ran
    bool stateWasAlreadyUnsafe{false};
    std::string reason;
    std::uint64_t beforeVersion{}, afterVersion{};
    std::vector<int> availableBefore, availableAfter;
    std::vector<int> allocationBefore, allocationAfter;
    std::vector<int> needBefore, needAfter, requested;
    SafetyResult safety;
};

bool validate(const State& state, std::string& error);
State makeDefaultSafeState();
SafetyResult safetyCheck(const State& state);
RequestResult requestResources(State& state, int processId, const std::vector<int>& request);
std::size_t estimateMemory(const State& state);
}

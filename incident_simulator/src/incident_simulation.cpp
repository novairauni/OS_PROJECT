#include "incident_simulation.h"
#include "deadlock_detector.h"
#include "graph_validator.h"
#include <algorithm>

namespace ds::incident {
namespace {
std::string joinIds(const std::vector<int>& ids, const char* prefix) {
    std::string text;
    for (const int id : ids) text += (text.empty() ? "" : ", ") + (prefix + std::to_string(id));
    return text.empty() ? "none" : text;
}
std::size_t indexOf(const std::vector<int>& ids, int id) {
    return static_cast<std::size_t>(std::find(ids.begin(), ids.end(), id) - ids.begin());
}
std::string vectorText(const std::vector<int>& values, const std::vector<int>& resourceIds) {
    std::string text;
    for (std::size_t j = 0; j < values.size(); ++j)
        if (values[j] > 0) text += (text.empty() ? "" : ", ") + std::to_string(values[j]) + " x R" + std::to_string(resourceIds[j]);
    return text.empty() ? "nothing" : text;
}
}

banker::State stateFromGraph(const graph::GraphModel& graph) {
    banker::State s;
    s.version = std::max<std::uint64_t>(1, graph.version);
    for (const auto& p : graph.processes) s.processIds.push_back(p.id);
    for (const auto& r : graph.resources) {
        s.resourceIds.push_back(r.id);
        s.total.push_back(r.instances);
    }
    const std::vector<std::vector<int>> zero(s.processIds.size(), std::vector<int>(s.resourceIds.size(), 0));
    s.allocation = s.maximum = s.need = s.request = zero;
    s.available = s.total;
    for (const auto& e : graph.edges) {
        const std::size_t i = indexOf(s.processIds, e.processId), j = indexOf(s.resourceIds, e.resourceId);
        if (i >= s.processIds.size() || j >= s.resourceIds.size()) continue;
        if (e.kind == EdgeKind::Allocation) {
            s.allocation[i][j] += e.quantity;
            s.available[j] -= e.quantity;
        } else {
            s.request[i][j] += e.quantity;
        }
    }
    for (std::size_t i = 0; i < s.processIds.size(); ++i)
        for (std::size_t j = 0; j < s.resourceIds.size(); ++j) {
            s.maximum[i][j] = std::min(s.total[j], s.allocation[i][j] + s.request[i][j]);
            s.need[i][j] = s.maximum[i][j] - s.allocation[i][j];
        }
    return s;
}

bool IncidentSimulation::create(const graph::GraphModel& source, VictimStrategy strategy, std::string& error) {
    const auto validation = graph::GraphValidator::validate(source);
    if (!validation.valid) { error = validation.errors.front(); return false; }
    if (source.processes.empty() || source.resources.empty() || source.edges.empty()) {
        error = "The graph needs at least one process, one resource and one edge.";
        return false;
    }
    const banker::State state = stateFromGraph(source);
    if (!banker::validate(state, error)) return false;
    *this = IncidentSimulation();
    source_ = source;
    strategy_ = strategy;
    graph_ = source;
    graph_.edges.clear();
    phase_ = Phase::Edges;
    return true;
}

TimelineEvent IncidentSimulation::make(std::string module, std::string event, std::string detail) const {
    TimelineEvent e;
    e.module = std::move(module);
    e.event = std::move(event);
    e.detail = std::move(detail);
    e.graph = graph_;
    e.state = state_;
    e.deadlockedProcessIds = deadlocked_;
    return e;
}

void IncidentSimulation::runDetection() {
    if (graph::DeadlockDetector::allResourcesSingleInstance(graph_)) {
        const auto result = graph::DeadlockDetector::detectSingleInstanceCycles(graph_);
        deadlocked_ = result.processIds;
        involvedResources_ = result.resourceIds;
        detectionMode_ = "DFS";
    } else {
        const auto result = graph::DeadlockDetector::detectMultipleInstances(graph_);
        deadlocked_ = result.deadlockedProcessIds;
        involvedResources_ = result.involvedResourceIds;
        detectionMode_ = "Matrix detection";
    }
}

void IncidentSimulation::applyStateToGraph() {
    graph_.edges.clear();
    for (std::size_t i = 0; i < state_.processIds.size(); ++i)
        for (std::size_t j = 0; j < state_.resourceIds.size(); ++j) {
            if (state_.allocation[i][j] > 0)
                graph_.edges.push_back({state_.processIds[i], state_.resourceIds[j], EdgeKind::Allocation, state_.allocation[i][j]});
            if (state_.request[i][j] > 0)
                graph_.edges.push_back({state_.processIds[i], state_.resourceIds[j], EdgeKind::Request, state_.request[i][j]});
        }
    ++graph_.version;
}

recovery::Input IncidentSimulation::recoveryInput() const {
    recovery::Input in;
    in.state = state_;
    in.deadlock.deadlockDetected = true;
    in.deadlock.deadlockedProcessIds = deadlocked_;
    in.deadlock.involvedResourceIds = involvedResources_;
    in.deadlock.snapshotVersion = state_.version;
    for (const auto& p : graph_.processes) {
        recovery::ProcessProfile profile;
        profile.processId = p.id;
        profile.priority = std::max(0, p.priority);
        in.profiles.push_back(profile);
    }
    for (std::size_t j = 0; j < graph_.resources.size(); ++j) {
        const auto& r = graph_.resources[j];
        ResourceInfo info;
        info.id = r.id;
        info.name = r.name;
        info.totalInstances = state_.total[j];
        info.availableInstances = state_.available[j];
        info.preemptible = r.preemptible;
        info.releaseWeight = r.releaseWeight;
        in.resources.push_back(info);
    }
    return in;
}

TimelineEvent IncidentSimulation::step() {
    switch (phase_) {
    case Phase::Edges: {
        const auto edge = source_.edges[edgeIndex_++];
        graph_.edges.push_back(edge);
        if (edgeIndex_ >= source_.edges.size()) phase_ = Phase::Detect;
        const bool held = edge.kind == EdgeKind::Allocation;
        return make("graph", held ? "resource.allocated" : "resource.requested",
                    "P" + std::to_string(edge.processId) + (held ? " holds " : " waits for ") + std::to_string(edge.quantity) +
                        " x R" + std::to_string(edge.resourceId) + ".");
    }
    case Phase::Detect:
        runDetection();
        state_ = stateFromGraph(graph_);
        deadlockFound_ = !deadlocked_.empty();
        resolved_ = !deadlockFound_;
        phase_ = Phase::Safety;
        return make("graph", "detection.completed",
                    detectionMode_ + (deadlockFound_ ? " found a deadlock: " + joinIds(deadlocked_, "P") + "." : " found no deadlock."));
    case Phase::Safety: {
        const auto safety = banker::safetyCheck(state_);
        requestIndex_ = 0;
        phase_ = Phase::Requests;
        return make("banker", "safety.checked",
                    safety.safe ? "Safe state. Sequence: " + joinIds(safety.safeSequence, "P") + "."
                                : "Unsafe state. Cannot finish: " + joinIds(safety.unfinishedProcesses, "P") + ".");
    }
    case Phase::Requests:
        while (requestIndex_ < state_.processIds.size()) {
            const std::size_t i = requestIndex_++;
            const std::vector<int> request = state_.request[i];
            if (std::all_of(request.begin(), request.end(), [](int q) { return q == 0; })) continue;
            banker::State copy = state_;  // replayed decision only: the incident state is not changed
            const auto decision = banker::requestResources(copy, state_.processIds[i], request);
            return make("banker", decision.granted ? "request.granted" : "request.denied",
                        "P" + std::to_string(state_.processIds[i]) + " asks for " + vectorText(request, state_.resourceIds) + ". " + decision.reason);
        }
        phase_ = deadlockFound_ ? Phase::Select : Phase::Cleanup;
        return step();
    case Phase::Select: {
        const auto selection = recovery::selectVictims(recoveryInput());
        const bool byCost = strategy_ == VictimStrategy::MinimumCost;
        victim_ = byCost ? selection.minimumCostVictim : selection.maximumEfficiencyVictim;
        if (victim_ < 0) {
            phase_ = Phase::Cleanup;
            return make("recovery", "recovery.failed", "No victim could be selected, so the deadlock remains.");
        }
        phase_ = Phase::Recover;
        return make("recovery", "victim.selected",
                    std::string(byCost ? "Minimum Recovery Cost" : "Maximum Resource Release per Cost") + " recommends P" + std::to_string(victim_) + ".");
    }
    case Phase::Recover: {
        const auto result = recovery::executeRecovery(recoveryInput(), {victim_}, recovery::RecoveryAction::Terminate,
                                                      strategy_ == VictimStrategy::MinimumCost ? "Minimum Recovery Cost" : "Maximum Resource Release per Cost");
        if (!result.successful) {
            phase_ = Phase::Cleanup;
            return make("recovery", "recovery.failed", result.explanation);
        }
        std::string released;
        for (std::size_t i = 0; i < result.releasedResourceIds.size(); ++i)
            released += (released.empty() ? "" : ", ") + std::to_string(result.releasedQuantities[i]) + " x R" + std::to_string(result.releasedResourceIds[i]);
        state_ = result.updatedState;
        applyStateToGraph();
        terminated_.push_back(victim_);
        phase_ = Phase::Recheck;
        auto event = make("recovery", "recovery.executed",
                          "P" + std::to_string(victim_) + " was terminated in the simulation and released " + (released.empty() ? "nothing" : released) + ".");
        event.victimId = victim_;
        return event;
    }
    case Phase::Recheck:
        runDetection();
        resolved_ = deadlocked_.empty();
        phase_ = resolved_ ? Phase::Cleanup : Phase::Select;
        return make("graph", "recheck.completed",
                    resolved_ ? "Recheck: the deadlock is resolved." : "Recheck: still deadlocked: " + joinIds(deadlocked_, "P") + ". Another victim is needed.");
    case Phase::Cleanup: {
        phase_ = Phase::Finished;
        auto event = make("incident", "simulation.finished",
                          !deadlockFound_ ? "Simulation finished. There was no deadlock to recover from."
                                          : resolved_ ? "Simulation finished. Terminated: " + joinIds(terminated_, "P") + "."
                                                      : "Simulation finished, but the deadlock was not resolved.");
        event.finalStep = true;
        return event;
    }
    case Phase::Empty:
    case Phase::Finished:
        break;
    }
    auto event = make("incident", "simulation.finished", "There is nothing left to simulate.");
    event.finalStep = true;
    return event;
}
}

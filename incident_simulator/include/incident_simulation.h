#pragma once
#include "banker_engine.h"
#include "graph_model.h"
#include "recovery_model.h"
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace ds::incident {
enum class VictimStrategy { MinimumCost, MaximumReleasePerCost };

// One entry of the incident timeline, with the state of all three modules at that moment.
struct TimelineEvent {
    std::string module;       // "graph", "banker", "recovery" or "incident"
    std::string event;        // e.g. "detection.completed"
    std::string detail;       // one plain sentence
    graph::GraphModel graph;  // Member 1: graph snapshot
    banker::State state;      // Member 2: allocation snapshot (empty before the banker step)
    std::vector<int> deadlockedProcessIds;
    int victimId{-1};         // recovery.executed only: the process that was terminated
    bool finalStep{false};    // the incident is over: its worker group must be cancelled now
};

// Runs one incident step by step on an isolated copy of a graph: replay the edges, detect, check
// safety, decide the pending requests, choose a victim, terminate it and check again. It has no
// GUI, process or Qt code, and never touches the live Graph, Banker or Recovery state.
class IncidentSimulation {
public:
    bool create(const graph::GraphModel& source, VictimStrategy strategy, std::string& error);
    bool ready() const { return phase_ != Phase::Empty; }
    bool finished() const { return phase_ == Phase::Finished; }
    TimelineEvent step();
    bool deadlockFound() const { return deadlockFound_; }
    bool resolved() const { return resolved_; }
    const std::vector<int>& terminatedIds() const { return terminated_; }
    const graph::GraphModel& source() const { return source_; }

private:
    enum class Phase { Empty, Edges, Detect, Safety, Requests, Select, Recover, Recheck, Cleanup, Finished };
    TimelineEvent make(std::string module, std::string event, std::string detail) const;
    void runDetection();
    void applyStateToGraph();
    recovery::Input recoveryInput() const;
    graph::GraphModel source_, graph_;
    banker::State state_;
    VictimStrategy strategy_{VictimStrategy::MinimumCost};
    Phase phase_{Phase::Empty};
    std::size_t edgeIndex_{0}, requestIndex_{0};
    std::vector<int> deadlocked_, involvedResources_, terminated_;
    std::string detectionMode_;
    int victim_{-1};
    bool deadlockFound_{false}, resolved_{false};
};

// Allocation, Request, Need and Available derived from a graph. Max is Allocation + Request.
banker::State stateFromGraph(const graph::GraphModel& graph);
}

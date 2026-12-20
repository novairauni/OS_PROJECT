#include "incident_simulation.h"
#include "scenario_library.h"
#include <cstdlib>
#include <iostream>

using namespace ds::incident;
using ds::graph::ScenarioLibrary;

static void check(bool condition, const std::string& what) {
    if (condition) return;
    std::cerr << "FAIL: " << what << '\n';
    std::exit(1);
}

static std::vector<TimelineEvent> run(IncidentSimulation& simulation) {
    std::vector<TimelineEvent> events;
    while (!simulation.finished() && events.size() < 1000) events.push_back(simulation.step());
    return events;
}

int main() {
    for (const auto strategy : {VictimStrategy::MinimumCost, VictimStrategy::MaximumReleasePerCost})
        for (const auto& scenario : ScenarioLibrary::list()) {
            const auto graph = ScenarioLibrary::create(scenario.id);
            IncidentSimulation simulation;
            std::string error;
            check(simulation.create(graph, strategy, error), scenario.id + ": create: " + error);
            const auto events = run(simulation);
            check(simulation.finished() && events.back().finalStep, scenario.id + ": finishes");
            check(simulation.resolved(), scenario.id + ": ends without a deadlock");
            const bool expected = scenario.id == "two_process" || scenario.id == "three_process" || scenario.id == "complex";
            check(simulation.deadlockFound() == expected, scenario.id + ": deadlock expected or not");
            check(simulation.terminatedIds().empty() != expected, scenario.id + ": a victim only when there is a deadlock");
            check(events.size() > graph.edges.size() && events[graph.edges.size() - 1].graph.edges.size() == graph.edges.size(),
                  scenario.id + ": every edge is replayed in order");
            std::size_t victims = 0, decisions = 0;
            for (const auto& event : events) {
                if (event.victimId > 0) ++victims;
                if (event.module == "banker") ++decisions;
            }
            check(victims == simulation.terminatedIds().size(), scenario.id + ": one event per victim");
            check(decisions >= 2, scenario.id + ": safety check and request decisions recorded");
            check(simulation.source().edges.size() == graph.edges.size(), scenario.id + ": the source graph is untouched");
        }
    {   // Two separate deadlocks: one victim is not enough, so selection must repeat.
        ds::graph::GraphModel graph;
        std::string error;
        for (int i = 0; i < 4; ++i) { ds::graph::GraphModelOps::addProcess(graph); ds::graph::GraphModelOps::addResource(graph); }
        const int next[] = {2, 1, 4, 3};
        for (int i = 1; i <= 4; ++i) {
            check(ds::graph::GraphModelOps::addEdge(graph, {i, i, ds::EdgeKind::Allocation, 1}, error), error);
            check(ds::graph::GraphModelOps::addEdge(graph, {i, next[i - 1], ds::EdgeKind::Request, 1}, error), error);
        }
        IncidentSimulation simulation;
        check(simulation.create(graph, VictimStrategy::MinimumCost, error), "two deadlocks: " + error);
        run(simulation);
        check(simulation.resolved() && simulation.terminatedIds().size() == 2, "two deadlocks need two victims");
    }
    {
        IncidentSimulation simulation;
        std::string error;
        check(!simulation.create({}, VictimStrategy::MinimumCost, error) && !error.empty(), "an empty graph is refused");
    }
    std::cout << "PASS: incident simulation on every sample, both strategies, repeated recovery and empty input\n";
    return 0;
}

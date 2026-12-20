#pragma once
#include "common_types.h"
#include <string>
#include <vector>

namespace ds::graph {
struct Point { double x{0}; double y{0}; };
struct ProcessNode { int id{}; std::string name; Point position; int priority{1}; };
struct ResourceNode { int id{}; std::string name; Point position; int instances{1}; bool preemptible{false}; double releaseWeight{1.0}; };
struct GraphEdge { int processId{}; int resourceId{}; EdgeKind kind{EdgeKind::Request}; int quantity{1}; };
struct GraphModel {
    std::string scenarioName{"Untitled scenario"};
    std::uint64_t version{1};
    std::vector<ProcessNode> processes;
    std::vector<ResourceNode> resources;
    std::vector<GraphEdge> edges;
    int nextProcessId{1};
    int nextResourceId{1};
};

class GraphModelOps {
public:
    static int addProcess(GraphModel& model, const std::string& name = {});
    static int addResource(GraphModel& model, const std::string& name = {}, int instances = 1);
    static bool removeProcess(GraphModel& model, int id);
    static bool removeResource(GraphModel& model, int id);
    static bool addEdge(GraphModel& model, const GraphEdge& edge, std::string& error);
    static bool removeEdge(GraphModel& model, std::size_t index);
    static const ProcessNode* findProcess(const GraphModel& model, int id);
    static const ResourceNode* findResource(const GraphModel& model, int id);
    static ProcessNode* findProcess(GraphModel& model, int id);
    static ResourceNode* findResource(GraphModel& model, int id);
};
}

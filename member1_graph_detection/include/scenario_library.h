#pragma once
#include "graph_model.h"
#include <string>
#include <vector>
namespace ds::graph {
struct ScenarioDescriptor { std::string id; std::string name; std::string description; };
class ScenarioLibrary {
public:
    static std::vector<ScenarioDescriptor> list();
    static GraphModel create(const std::string& id);
};
}

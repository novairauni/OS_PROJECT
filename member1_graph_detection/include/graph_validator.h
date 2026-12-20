#pragma once
#include "graph_model.h"
#include <string>
#include <vector>

namespace ds::graph {
struct ValidationResult {
    bool valid{true};
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
};
class GraphValidator {
public:
    static ValidationResult validate(const GraphModel& model);
};
}

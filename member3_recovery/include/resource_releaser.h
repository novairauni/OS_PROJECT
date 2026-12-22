#pragma once
#include "recovery_model.h"
namespace ds::recovery {
bool releaseForTermination(ResourceSnapshot&, std::size_t processIndex, std::vector<int>& released);
bool preemptEligibleResources(ResourceSnapshot&, std::size_t processIndex,
                              const std::vector<ResourceInfo>&, std::vector<int>& released,
                              std::vector<int>& blocked);
}

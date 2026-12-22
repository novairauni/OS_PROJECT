#pragma once
#include "recovery_model.h"
namespace ds::recovery {
Result executeRecovery(const Input&, const std::vector<int>&, RecoveryAction, const std::string&);
bool verifyNoDeadlock(const ResourceSnapshot&, const DeadlockReport&, std::vector<int>& remaining);
}

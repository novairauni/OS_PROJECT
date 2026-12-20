#pragma once
#include "recovery_model.h"
namespace ds::recovery { Selection selectVictims(const Input& input);
// One strategy at a time (-1 if the input is invalid). Both share the scoring step used by selectVictims().
int selectMinimumCostVictim(const Input& input);
int selectMaximumReleaseVictim(const Input& input);
}

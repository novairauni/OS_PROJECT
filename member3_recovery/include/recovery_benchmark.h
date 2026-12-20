#pragma once
#include "recovery_model.h"
#include <string>
#include <vector>
namespace ds::recovery {
struct SelectionBenchmarkRow {
    int deadlockedProcesses{};
    int repetitions{};
    double minimumCostMs{};         // strategy A, average time per selection
    double maximumReleaseMs{};      // strategy B, average time per selection
    int minimumCostVictim{-1};
    int maximumReleaseVictim{-1};
};
// Deterministic circular wait of n processes over n single-instance resources.
Input makeSelectionBenchmarkInput(int deadlockedProcesses, unsigned seed);
std::vector<SelectionBenchmarkRow> runSelectionBenchmark(int repetitions = 20);
std::string selectionBenchmarkCsv(const std::vector<SelectionBenchmarkRow>& rows);
}

#pragma once
#include <atomic>
#include <string>
#include <vector>

namespace ds::incident {
struct GroupExperimentRow {
    int workers{0};
    int repetitions{0};
    double cancellationMs{0};  // average: SIGTERM to the group -> every worker ended
    double cleanupMs{0};       // average: waitpid for every worker + empty-group check
    bool allReaped{true};
};

// Section 5 experiment: incident size (number of workers) against cancellation and cleanup time.
std::vector<GroupExperimentRow> runWorkerGroupExperiment(const std::string& workerExecutable, const std::vector<int>& sizes,
                                                         int repetitions, std::string& error,
                                                         const std::atomic<bool>* stop = nullptr);
std::vector<int> standardGroupSizes();
std::string groupExperimentCsv(const std::vector<GroupExperimentRow>& rows);
}

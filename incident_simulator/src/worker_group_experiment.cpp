#include "worker_group_experiment.h"
#include "incident_process_group.h"
#include <iomanip>
#include <sstream>

namespace ds::incident {
std::vector<int> standardGroupSizes() { return {1, 2, 4, 8, 16, 32, 64}; }

std::vector<GroupExperimentRow> runWorkerGroupExperiment(const std::string& workerExecutable, const std::vector<int>& sizes,
                                                         int repetitions, std::string& error, const std::atomic<bool>* stop) {
    std::vector<GroupExperimentRow> rows;
    for (const int size : sizes) {
        std::vector<std::string> roles;
        for (int i = 0; i < size; ++i) roles.push_back("W" + std::to_string(i + 1));
        GroupExperimentRow row;
        row.workers = size;
        for (int i = 0; i < repetitions; ++i) {
            if (stop && stop->load()) return rows;
            IncidentProcessGroup group;
            if (!group.start(workerExecutable, roles, error)) return rows;
            const CleanupReport report = group.cancel();
            row.cancellationMs += report.cancellationMs;
            row.cleanupMs += report.cleanupMs;
            row.allReaped = row.allReaped && report.reaped == size && report.groupEmpty && !report.escalated;
            ++row.repetitions;
        }
        if (row.repetitions > 0) {
            row.cancellationMs /= row.repetitions;
            row.cleanupMs /= row.repetitions;
        }
        rows.push_back(row);
    }
    return rows;
}

std::string groupExperimentCsv(const std::vector<GroupExperimentRow>& rows) {
    std::ostringstream out;
    out << "workers,repetitions,cancellation_ms,cleanup_ms,all_reaped\n" << std::fixed << std::setprecision(4);
    for (const auto& row : rows)
        out << row.workers << ',' << row.repetitions << ',' << row.cancellationMs << ',' << row.cleanupMs << ','
            << (row.allReaped ? "yes" : "no") << '\n';
    return out.str();
}
}

// Usage: worker_group_tests <path to incident_worker> [output.csv]
// Checks the incident process group, then runs the worker-count experiment and prints its CSV.
#include "incident_process_group.h"
#include "worker_group_experiment.h"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {
void check(bool condition, const std::string& what) {
    if (condition) return;
    std::cerr << "FAIL: " << what << '\n';
    std::exit(1);
}
}

int main(int argc, char** argv) {
    using namespace ds::incident;
    if (argc < 2) {
        std::cerr << "Usage: worker_group_tests <incident_worker> [output.csv]\n";
        return 2;
    }
    const std::string worker = argv[1];
    std::string error;
    {
        IncidentProcessGroup group;
        check(group.start(worker, {"P1", "P2", "P3"}, error), "start: " + error);
        check(group.aliveCount() == 3 && group.groupId() > 1, "three workers running");
        check(group.groupId() != getpgrp(), "workers are not in the application's own group");
        for (const auto& w : group.workers()) check(getpgid(w.pid) == group.groupId(), w.role + " is in the group");
        check(group.terminateWorker("P1", error), "terminate one victim: " + error);
        check(group.aliveCount() == 2, "only the victim ended");
        check(!group.terminateWorker("P1", error), "a reaped victim is refused");
        error.clear();

        check(group.pause(error), "pause: " + error);
        int status = 0;
        check(waitpid(group.workers()[1].pid, &status, WUNTRACED) == group.workers()[1].pid && WIFSTOPPED(status), "P2 is stopped");
        check(group.resume(error), "resume: " + error);
        check(group.pause(error), "pause again: " + error);
        const auto report = group.cancel();  // cancelling a paused incident must work as well
        check(report.workers == 2 && report.reaped == 2 && report.groupEmpty && !report.escalated, "cancel reaps every worker");
        check(!group.pause(error), "a cancelled group cannot be paused");
        error.clear();
    }
    {
        IncidentProcessGroup group;
        check(group.start(worker, {"P1", "P2"}, error), "start: " + error);
        kill(group.workers()[0].pid, SIGKILL);  // a worker killed from outside
        std::vector<std::string> lost;
        for (int i = 0; i < 200 && lost.empty(); ++i) { poll(nullptr, 0, 10); lost = group.collectLost(); }
        check(lost == std::vector<std::string>{"P1"}, "the lost worker is noticed and reaped");
        const auto report = group.cancel();
        check(report.reaped == 1 && report.groupEmpty, "the remaining worker is reaped");
    }
    {
        IncidentProcessGroup group;
        check(!group.start("/nonexistent/incident_worker", {"P1"}, error) && !error.empty(), "a missing worker is reported");
        check(group.aliveCount() == 0, "nothing is left behind");
        error.clear();
    }
    const auto rows = runWorkerGroupExperiment(worker, standardGroupSizes(), 5, error);
    check(error.empty() && rows.size() == standardGroupSizes().size(), "experiment: " + error);
    for (const auto& row : rows) check(row.allReaped, "experiment reaps all workers");
    const std::string csv = groupExperimentCsv(rows);
    std::cout << csv;
    if (argc > 2) {
        std::ofstream file(argv[2]);
        file << csv;
        check(static_cast<bool>(file), std::string("write ") + argv[2]);
    }
    return 0;
}

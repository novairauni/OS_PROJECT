#pragma once
#include <string>
#include <vector>
#include <sys/types.h>

namespace ds::incident {
struct GroupWorker {
    std::string role;       // simulated process this worker stands for, e.g. "P1"
    pid_t pid{-1};
    bool reaped{false};
    bool lost{false};       // ended by itself or was killed from outside
    int waitStatus{0};
};

struct CleanupReport {
    int workers{0};             // workers still alive when cancellation started
    int reaped{0};              // of those, how many waitpid() collected
    bool escalated{false};      // SIGKILL was needed because SIGTERM was not enough
    bool groupEmpty{false};     // killpg(pgid, 0) confirmed that nothing is left in the group
    double cancellationMs{0};   // SIGTERM sent -> every worker has ended
    double cleanupMs{0};        // every worker has ended -> all reaped, group verified empty
};

// The worker set of one incident: every worker is an incident_worker child of this application and
// all of them share one process group (setpgid/getpgid), so killpg() pauses, resumes or cancels the
// whole incident at once and waitpid() reaps it. No other process is ever signalled.
class IncidentProcessGroup {
public:
    IncidentProcessGroup() = default;
    ~IncidentProcessGroup();
    IncidentProcessGroup(const IncidentProcessGroup&) = delete;
    IncidentProcessGroup& operator=(const IncidentProcessGroup&) = delete;

    bool start(const std::string& executable, const std::vector<std::string>& roles, std::string& error);
    bool pause(std::string& error);    // killpg(SIGSTOP)
    bool resume(std::string& error);   // killpg(SIGCONT)
    bool terminateWorker(const std::string& role, std::string& error);  // one victim only
    std::vector<std::string> collectLost();  // reaps workers that ended without being asked to
    CleanupReport cancel();

    pid_t groupId() const { return groupId_; }
    int aliveCount() const;
    const std::vector<GroupWorker>& workers() const { return workers_; }

private:
    bool signalGroup(int signalNumber, std::string& error);
    bool waitReady(std::size_t count, std::string& error);
    void closePipes();
    std::vector<GroupWorker> workers_;
    pid_t groupId_{-1};
    int controlFd_{-1};  // workers exit when this closes, so none can outlive the application
    int statusFd_{-1};   // READY lines; end-of-file means every worker has ended
};
}

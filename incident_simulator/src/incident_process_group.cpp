#include "incident_process_group.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

namespace ds::incident {
namespace {
using Clock = std::chrono::steady_clock;
double elapsedMs(Clock::time_point from) {
    return std::chrono::duration<double, std::milli>(Clock::now() - from).count();
}
std::string systemError(const char* call) { return std::string(call) + ": " + std::strerror(errno); }
void closeFd(int& fd) {
    if (fd >= 0) ::close(fd);
    fd = -1;
}
// Waits until end-of-file, i.e. until every worker has ended and its end of the pipe is closed.
bool waitForEnd(int fd, int timeoutMs) {
    const auto start = Clock::now();
    char buffer[256];
    while (true) {
        const int left = timeoutMs - static_cast<int>(elapsedMs(start));
        if (left <= 0) return false;
        pollfd input{fd, POLLIN, 0};
        const int rc = poll(&input, 1, left);
        if (rc < 0 && errno == EINTR) continue;
        if (rc <= 0) return false;
        const ssize_t n = ::read(fd, buffer, sizeof(buffer));
        if (n == 0) return true;
        if (n < 0 && errno != EINTR) return false;
    }
}
}

IncidentProcessGroup::~IncidentProcessGroup() { cancel(); }

int IncidentProcessGroup::aliveCount() const {
    return static_cast<int>(std::count_if(workers_.begin(), workers_.end(), [](const GroupWorker& w) { return !w.reaped; }));
}

bool IncidentProcessGroup::start(const std::string& executable, const std::vector<std::string>& roles, std::string& error) {
    if (aliveCount() > 0) { error = "This incident already has running workers."; return false; }
    if (roles.empty()) { error = "An incident needs at least one worker."; return false; }
    cancel();
    workers_.clear();
    groupId_ = -1;

    int control[2]{-1, -1}, status[2]{-1, -1};
    if (pipe2(control, O_CLOEXEC) != 0 || pipe2(status, O_CLOEXEC) != 0) {
        error = systemError("pipe");
        for (int& fd : control) closeFd(fd);
        for (int& fd : status) closeFd(fd);
        return false;
    }
    controlFd_ = control[1];
    statusFd_ = status[0];

    for (const auto& role : roles) {
        const pid_t pid = fork();
        if (pid < 0) {
            error = systemError("fork");
            break;
        }
        if (pid == 0) {
            setpgid(0, groupId_ > 0 ? groupId_ : 0);  // the first worker leads the group
            dup2(control[0], STDIN_FILENO);
            dup2(status[1], STDOUT_FILENO);
            char* const args[] = {const_cast<char*>(executable.c_str()), const_cast<char*>(role.c_str()), nullptr};
            execv(args[0], args);
            _exit(127);
        }
        if (groupId_ < 0) groupId_ = pid;
        setpgid(pid, groupId_);  // repeated here so the group exists whichever side runs first
        GroupWorker worker;
        worker.role = role;
        worker.pid = pid;
        workers_.push_back(worker);
    }
    closeFd(control[0]);
    closeFd(status[1]);

    if (error.empty())
        for (const auto& worker : workers_)
            if (getpgid(worker.pid) != groupId_) {
                error = "Worker " + worker.role + " did not join the incident process group.";
                break;
            }
    if (error.empty()) waitReady(workers_.size(), error);
    if (!error.empty()) {
        cancel();
        return false;
    }
    return true;
}

bool IncidentProcessGroup::waitReady(std::size_t count, std::string& error) {
    std::size_t ready = 0;
    char buffer[4096];
    const auto start = Clock::now();
    while (ready < count) {
        const int left = 5000 - static_cast<int>(elapsedMs(start));
        if (left <= 0) { error = "The incident workers did not start within 5 seconds."; return false; }
        pollfd input{statusFd_, POLLIN, 0};
        const int rc = poll(&input, 1, left);
        if (rc < 0 && errno == EINTR) continue;
        if (rc < 0) { error = systemError("poll"); return false; }
        if (rc == 0) continue;
        const ssize_t n = ::read(statusFd_, buffer, sizeof(buffer));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { error = "The incident workers ended during start-up. Check that incident_worker was built."; return false; }
        ready += static_cast<std::size_t>(std::count(buffer, buffer + n, '\n'));  // one READY line each
    }
    return true;
}

bool IncidentProcessGroup::signalGroup(int signalNumber, std::string& error) {
    if (groupId_ <= 1 || aliveCount() == 0) { error = "The incident has no running workers."; return false; }
    if (killpg(groupId_, signalNumber) != 0) { error = systemError("killpg"); return false; }
    return true;
}

bool IncidentProcessGroup::pause(std::string& error) { return signalGroup(SIGSTOP, error); }
bool IncidentProcessGroup::resume(std::string& error) { return signalGroup(SIGCONT, error); }

bool IncidentProcessGroup::terminateWorker(const std::string& role, std::string& error) {
    for (auto& worker : workers_) {
        if (worker.role != role || worker.reaped) continue;
        // The pid cannot have been reused: it has not been reaped yet.
        kill(worker.pid, SIGTERM);
        kill(worker.pid, SIGCONT);  // a paused worker handles SIGTERM only once it runs again
        const auto start = Clock::now();
        bool killed = false;
        while (true) {
            const pid_t rc = waitpid(worker.pid, &worker.waitStatus, WNOHANG);
            if (rc == worker.pid) { worker.reaped = true; return true; }
            if (rc < 0 && errno != EINTR) { worker.reaped = true; error = systemError("waitpid"); return false; }
            if (!killed && elapsedMs(start) > 1000) { kill(worker.pid, SIGKILL); killed = true; }
            poll(nullptr, 0, 2);
        }
    }
    error = "No running worker for " + role + ".";
    return false;
}

std::vector<std::string> IncidentProcessGroup::collectLost() {
    std::vector<std::string> lost;
    for (auto& worker : workers_) {
        if (worker.reaped) continue;
        const pid_t rc = waitpid(worker.pid, &worker.waitStatus, WNOHANG);
        if (rc == worker.pid || (rc < 0 && errno == ECHILD)) {
            worker.reaped = true;
            worker.lost = true;
            lost.push_back(worker.role);
        }
    }
    return lost;
}

CleanupReport IncidentProcessGroup::cancel() {
    CleanupReport report;
    report.workers = aliveCount();
    if (report.workers == 0) {
        closePipes();
        report.groupEmpty = true;
        return report;
    }
    const auto cancelStart = Clock::now();
    killpg(groupId_, SIGTERM);
    killpg(groupId_, SIGCONT);  // wake a paused group so that it can handle SIGTERM
    if (!waitForEnd(statusFd_, 2000)) {
        report.escalated = true;
        killpg(groupId_, SIGKILL);
        waitForEnd(statusFd_, 2000);
    }
    report.cancellationMs = elapsedMs(cancelStart);

    const auto cleanupStart = Clock::now();
    for (auto& worker : workers_) {
        if (worker.reaped) continue;
        pid_t rc;
        do { rc = waitpid(worker.pid, &worker.waitStatus, 0); } while (rc < 0 && errno == EINTR);
        worker.reaped = true;
        if (rc == worker.pid) ++report.reaped;
    }
    errno = 0;
    report.groupEmpty = killpg(groupId_, 0) != 0 && errno == ESRCH;
    closePipes();
    report.cleanupMs = elapsedMs(cleanupStart);
    return report;
}

void IncidentProcessGroup::closePipes() {
    closeFd(controlFd_);
    closeFd(statusFd_);
}
}

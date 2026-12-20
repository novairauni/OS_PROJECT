// One worker of an incident's process group. It stands for one simulated process: it reports that it
// is ready and then blocks, as a deadlocked process would, until the incident is cancelled.
// It ends on SIGTERM/SIGINT, or when the application closes the control pipe (stdin).
#include <cerrno>
#include <cstdio>
#include <poll.h>
#include <signal.h>
#include <unistd.h>

namespace {
volatile sig_atomic_t stopRequested = 0;
void onStop(int) { stopRequested = 1; }
}

int main(int argc, char** argv) {
    sigset_t stopSignals, previous;
    sigemptyset(&stopSignals);
    sigaddset(&stopSignals, SIGTERM);
    sigaddset(&stopSignals, SIGINT);
    sigprocmask(SIG_BLOCK, &stopSignals, &previous);  // delivered only inside ppoll(), so none is missed
    struct sigaction action{};
    sigemptyset(&action.sa_mask);
    action.sa_handler = onStop;
    sigaction(SIGTERM, &action, nullptr);
    sigaction(SIGINT, &action, nullptr);

    char line[128];
    const int length = std::snprintf(line, sizeof(line), "READY %.32s pid=%ld pgid=%ld\n", argc > 1 ? argv[1] : "worker",
                                     static_cast<long>(getpid()), static_cast<long>(getpgid(0)));
    if (length <= 0 || write(STDOUT_FILENO, line, static_cast<size_t>(length)) != length) return 1;

    sigset_t waitMask = previous;
    sigdelset(&waitMask, SIGTERM);
    sigdelset(&waitMask, SIGINT);
    while (!stopRequested) {
        pollfd control{STDIN_FILENO, POLLIN, 0};
        const int rc = ppoll(&control, 1, nullptr, &waitMask);
        if (rc < 0 && errno == EINTR) continue;
        if (rc < 0) return 1;
        char buffer[16];
        if (rc > 0 && read(STDIN_FILENO, buffer, sizeof(buffer)) <= 0) break;  // the application is gone
    }
    return 0;
}

#pragma once
#include <sys/types.h>

namespace ds {
struct OwnedWorkerProcess {
    pid_t pid{-1};
    bool running{false};
    bool reaped{false};
    int exitStatus{-1};
};
}

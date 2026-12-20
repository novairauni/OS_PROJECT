#pragma once
#include "graph_model.h"
#include <pthread.h>
#include <semaphore.h>
#include <deque>
#include <functional>
#include <atomic>
#include <mutex>
#include <string>
#include <vector>

namespace ds::graph {
struct RuntimeEvent { std::string type; std::string detail; double value{}; };
class PosixRuntime {
public:
    using EventCallback = std::function<void(const RuntimeEvent&)>;
    PosixRuntime();
    ~PosixRuntime();
    bool start(EventCallback callback, std::string& error);
    void submit(const GraphModel& snapshot);
    void stop();
    bool running() const;
private:
    static void* detectionEntry(void* self);
    static void* analyticsEntry(void* self);
    void detectionLoop();
    void analyticsLoop();
    pthread_t detectionThread_{}, analyticsThread_{};
    pthread_mutex_t dataMutex_{};
    sem_t detectionJobs_{}, analyticsJobs_{};
    std::deque<GraphModel> detectionQueue_, analyticsQueue_;
    GraphModel protectedGraphSnapshot_;
    EventCallback callback_;
    std::atomic_bool started_{false};
    std::atomic_bool stopping_{false};
    bool detectionSemReady_{false}, analyticsSemReady_{false}, mutexReady_{false};
};
}

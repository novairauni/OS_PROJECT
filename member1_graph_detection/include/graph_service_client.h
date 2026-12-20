#pragma once
#include <QJsonObject>
#include <QString>
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <sys/types.h>

namespace ds::graph {
// Owns the long-lived "graph_engine_worker --service" child process: fork + exec, one pipe pair,
// SIGUSR1 forwarding, and reaping with waitpid. start/submit/requestSnapshot/stop are called from the GUI thread.
class GraphServiceClient {
public:
    // Called on the reader thread for every JSON line from the worker. When the worker ends by itself,
    // one last {"event":"service.exited","unexpected":bool,"detail":...} is delivered after it was reaped.
    using EventCallback = std::function<void(const QJsonObject&)>;
    GraphServiceClient() = default;
    ~GraphServiceClient();
    GraphServiceClient(const GraphServiceClient&) = delete;
    GraphServiceClient& operator=(const GraphServiceClient&) = delete;

    bool start(const QString& executablePath, EventCallback callback, QString& error);
    bool running() const { return running_; }
    bool submit(const QJsonObject& graph);  // false if the worker did not accept the update
    bool requestSnapshot();                 // sends SIGUSR1 to the worker
    long workerPid() const { return static_cast<long>(pid_.load()); }
    void stop();

private:
    void readLoop(int fd);
    EventCallback callback_;
    std::thread reader_;
    std::mutex processMutex_;  // pid_ may only be signalled while it has not been reaped
    std::atomic<pid_t> pid_{-1};
    int requestFd_{-1};
    std::atomic<bool> running_{false};
    std::atomic<bool> stopping_{false};
};
}

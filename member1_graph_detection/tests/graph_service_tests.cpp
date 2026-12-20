// Usage: graph_service_tests <path to graph_engine_worker>
// End-to-end check of "graph_engine_worker --service": background detection, SIGUSR1 export,
// automatic notice of a killed worker, and a clean stop that leaves no child process behind.
#include "graph_json.h"
#include "graph_service_client.h"
#include "scenario_library.h"
#include <QCoreApplication>
#include <QFile>
#include <QStringList>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <thread>
#include <signal.h>
#include <sys/wait.h>

namespace {
std::mutex eventMutex;
QStringList events;
QString snapshotFile;

void check(bool condition, const char* what) {
    if (condition) return;
    std::cerr << "FAIL: " << what << '\n';
    std::exit(1);
}

bool waitForEvent(const QString& name) {
    for (int i = 0; i < 500; ++i) {
        {
            const std::lock_guard<std::mutex> lock(eventMutex);
            if (events.contains(name)) return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    Q_UNUSED(app);
    check(argc > 1, "the path to graph_engine_worker is required");
    signal(SIGPIPE, SIG_IGN);  // as in the application
    const auto onEvent = [](const QJsonObject& event) {
        const std::lock_guard<std::mutex> lock(eventMutex);
        events.append(event.value("event").toString());
        if (event.value("event").toString() == "snapshot.exported") snapshotFile = event.value("detail").toString();
    };

    ds::graph::GraphServiceClient client;
    QString error;
    check(client.start(QString::fromLocal8Bit(argv[1]), onEvent, error), "the service starts");
    check(waitForEvent("service.ready"), "the service reports that it is ready");
    const auto graph = ds::graph::ScenarioLibrary::create("two_process");
    check(client.submit(ds::graph::toJson(graph)), "a graph update is accepted");
    check(client.requestSnapshot(), "SIGUSR1 is sent");
    check(waitForEvent("snapshot.exported"), "SIGUSR1 exports a snapshot");
    QFile file(snapshotFile);
    check(file.open(QIODevice::ReadOnly) && !file.readAll().isEmpty(), "the snapshot file has content");
    client.stop();
    check(!client.running() && client.workerPid() == -1, "the stopped worker is reaped");
    {
        const std::lock_guard<std::mutex> lock(eventMutex);
        check(!events.contains("service.exited"), "a requested stop is not reported as a crash");
        events.clear();
    }

    check(client.start(QString::fromLocal8Bit(argv[1]), onEvent, error), "the service starts again");
    check(waitForEvent("service.ready"), "the second service is ready");
    kill(static_cast<pid_t>(client.workerPid()), SIGKILL);
    check(waitForEvent("service.exited"), "a killed worker is reported");
    client.stop();
    check(waitpid(-1, nullptr, WNOHANG) == -1 && errno == ECHILD, "no child process is left");
    std::cout << "PASS: service start, graph update, SIGUSR1 export, stop, crash notice and reaping\n";
    return 0;
}

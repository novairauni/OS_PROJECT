#include "deadlock_detector.h"
#include "graph_json.h"
#include "message_protocol.h"
#include "posix_runtime.h"
#include <QCoreApplication>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <utility>
#include <poll.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <unistd.h>

namespace {
// graph_engine_worker (Member 1)
//   no argument : one detection request on stdin, one result on stdout, then exit (Detect button).
//   --service   : stays alive; every graph change is sent on stdin and checked in the background.
// Both modes run a detection pthread (non-default stack) and an analytics pthread, and both
// install the SIGUSR1 handler: it only sets a flag, then the worker exports its graph snapshot.
volatile sig_atomic_t snapshotRequested = 0;
volatile sig_atomic_t shutdownRequested = 0;
void onSignal(int sig) {
    if (sig == SIGUSR1) snapshotRequested = 1;
    else shutdownRequested = 1;
}

void installHandlers(bool service) {
    struct sigaction action{};
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;  // a signal must not abort reading the request
    action.sa_handler = onSignal;
    sigaction(SIGUSR1, &action, nullptr);
    if (service) {  // one-shot mode keeps the default action: Ctrl+C simply ends it
        sigaction(SIGINT, &action, nullptr);
        sigaction(SIGTERM, &action, nullptr);
    }
}

QString snapshotPath() { return QDir::tempPath() + "/deadlock_studio_graph_snapshot.json"; }

// Serves the --service mode: JSON Lines from both pthreads and the main thread must not interleave.
std::mutex outputMutex;
void writeEvent(const QJsonObject& event) {
    const std::string line = QJsonDocument(event).toJson(QJsonDocument::Compact).toStdString() + "\n";
    const std::lock_guard<std::mutex> lock(outputMutex);
    const char* data = line.data();
    std::size_t left = line.size();
    while (left > 0) {
        const ssize_t n = ::write(STDOUT_FILENO, data, left);
        if (n > 0) { data += n; left -= static_cast<std::size_t>(n); }
        else if (n < 0 && errno == EINTR) continue;
        else return;
    }
}

QJsonObject detect(const ds::graph::GraphModel& model, bool matrix, int& exitCode) {
    exitCode = 0;
    QJsonObject response;
    response["ok"] = true;
    response["mode"] = matrix ? "matrix" : "dfs";

    if (matrix) {
        const auto result = ds::graph::DeadlockDetector::detectMultipleInstances(model);
        if (result.status != ds::graph::DetectionStatus::Ok) {
            QJsonObject refused{{"ok", false}, {"mode", "matrix"}, {"error", QString::fromStdString(result.explanation)}};
            exitCode = 2;
            return refused;
        }
        response["deadlock"] = result.deadlockDetected;
        response["explanation"] = QString::fromStdString(result.explanation);
        response["elapsed_ms"] = result.metrics.elapsedMilliseconds;
        response["visited_nodes"] = static_cast<qint64>(result.metrics.visitedNodes);
        response["processed_edges"] = static_cast<qint64>(result.metrics.processedEdges);
        response["detected_cycles"] = static_cast<qint64>(result.metrics.detectedCycles);
        response["detected_process_count"] = static_cast<qint64>(result.metrics.detectedProcesses);
        response["estimated_memory_bytes"] = static_cast<qint64>(result.metrics.estimatedMemoryBytes);

        QJsonArray processes, resources, trace, initialWork, initialFinish;
        for (int value : result.initialWork) initialWork.append(value);
        for (bool value : result.initialFinish) initialFinish.append(value);
        response["initial_work"] = initialWork;
        response["initial_finish"] = initialFinish;
        for (int id : result.deadlockedProcessIds) processes.append(id);
        for (int id : result.involvedResourceIds) resources.append(id);
        response["deadlocked_processes"] = processes;
        response["involved_resources"] = resources;

        for (const auto& step : result.trace) {
            QJsonObject item;
            QJsonArray before, after, finish;
            item["process_id"] = step.processId;
            for (int value : step.workBefore) before.append(value);
            for (int value : step.workAfter) after.append(value);
            for (bool value : step.finishAfter) finish.append(value);
            item["work_before"] = before;
            item["work_after"] = after;
            item["finish_after"] = finish;
            trace.append(item);
        }
        response["trace"] = trace;
        QJsonArray finalFinish;
        for (bool value : result.finalFinish) finalFinish.append(value);
        response["final_finish"] = finalFinish;
    } else {
        const auto result = ds::graph::DeadlockDetector::detectSingleInstanceCycles(model);
        if (result.status != ds::graph::DetectionStatus::Ok) {
            QJsonObject refused{{"ok", false}, {"mode", "dfs"}, {"error", QString::fromStdString(result.explanation)}};
            exitCode = 2;
            return refused;
        }
        response["deadlock"] = result.deadlockDetected;
        response["explanation"] = QString::fromStdString(result.explanation);
        response["elapsed_ms"] = result.metrics.elapsedMilliseconds;
        response["visited_nodes"] = static_cast<qint64>(result.metrics.visitedNodes);
        response["processed_edges"] = static_cast<qint64>(result.metrics.processedEdges);
        response["detected_cycles"] = static_cast<qint64>(result.metrics.detectedCycles);
        response["detected_process_count"] = static_cast<qint64>(result.metrics.detectedProcesses);
        response["estimated_memory_bytes"] = static_cast<qint64>(result.metrics.estimatedMemoryBytes);

        QJsonArray processes, resources, cycle, cycleEdges;
        for (auto index : result.cycleEdgeIndices) cycleEdges.append(static_cast<qint64>(index));
        for (int id : result.processIds) processes.append(id);
        for (int id : result.resourceIds) resources.append(id);
        for (const auto& key : result.cycleNodeKeys) cycle.append(QString::fromStdString(key));
        response["deadlocked_processes"] = processes;
        response["involved_resources"] = resources;
        response["cycle_nodes"] = cycle;
        response["cycle_edge_indices"] = cycleEdges;
        QJsonArray cycles, allNodes, allEdges, cycleProcesses;
        for (const auto& c : result.cycles) { QJsonArray keys; for (const auto& k : c) keys.append(QString::fromStdString(k)); cycles.append(keys); }
        for (const auto& k : result.allCycleNodeKeys) allNodes.append(QString::fromStdString(k));
        for (auto index : result.allCycleEdgeIndices) allEdges.append(static_cast<qint64>(index));
        for (int id : result.cycleProcessIds) cycleProcesses.append(id);
        response["cycles"] = cycles;
        response["all_cycle_nodes"] = allNodes;
        response["all_cycle_edge_indices"] = allEdges;
        response["cycle_processes"] = cycleProcesses;
    }

    return response;
}

// One-shot mode: the graph is shared by two pthreads under a mutex; semaphores count pending jobs.
struct Job {
    pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
    sem_t detectionJobs{}, analyticsJobs{};
    ds::graph::GraphModel model;
    bool matrix{false};
    int exitCode{0};
    QJsonObject result, analytics;
};

void waitFor(sem_t& semaphore) { while (sem_wait(&semaphore) != 0 && errno == EINTR) {} }

void* detectionThread(void* raw) {
    auto* job = static_cast<Job*>(raw);
    waitFor(job->detectionJobs);
    pthread_mutex_lock(&job->mutex);
    const ds::graph::GraphModel model = job->model;
    const bool matrix = job->matrix;
    pthread_mutex_unlock(&job->mutex);
    int exitCode = 0;
    const QJsonObject result = detect(model, matrix, exitCode);
    pthread_mutex_lock(&job->mutex);
    job->result = result;
    job->exitCode = exitCode;
    pthread_mutex_unlock(&job->mutex);
    return nullptr;
}

void* analyticsThread(void* raw) {
    auto* job = static_cast<Job*>(raw);
    waitFor(job->analyticsJobs);
    pthread_mutex_lock(&job->mutex);
    const ds::graph::GraphModel model = job->model;
    pthread_mutex_unlock(&job->mutex);
    int requests = 0, allocations = 0;
    for (const auto& edge : model.edges) {
        if (edge.kind == ds::EdgeKind::Request) ++requests;
        else ++allocations;
    }
    const QJsonObject analytics{{"processes", static_cast<int>(model.processes.size())},
                                {"resources", static_cast<int>(model.resources.size())},
                                {"request_edges", requests},
                                {"allocation_edges", allocations}};
    pthread_mutex_lock(&job->mutex);
    job->analytics = analytics;
    pthread_mutex_unlock(&job->mutex);
    return nullptr;
}

// Returns an empty string on success, otherwise what failed.
std::string runThreads(Job& job) {
    if (sem_init(&job.detectionJobs, 0, 0) != 0) return std::string("sem_init detection: ") + std::strerror(errno);
    if (sem_init(&job.analyticsJobs, 0, 0) != 0) {
        const std::string error = std::string("sem_init analytics: ") + std::strerror(errno);
        sem_destroy(&job.detectionJobs);
        return error;
    }
    std::string error;
    pthread_attr_t attr;
    pthread_t detection{}, analytics{};
    bool detectionStarted = false, analyticsStarted = false;
    int rc = pthread_attr_init(&attr);
    if (rc != 0) error = std::string("pthread_attr_init: ") + std::strerror(rc);
    else {
        // Detection uses recursive DFS, so its stack is larger than the 8 MiB default.
        rc = pthread_attr_setstacksize(&attr, static_cast<std::size_t>(16) * 1024 * 1024);
        if (rc != 0) error = std::string("pthread_attr_setstacksize: ") + std::strerror(rc);
        else {
            rc = pthread_create(&detection, &attr, detectionThread, &job);
            if (rc != 0) error = std::string("pthread_create detection: ") + std::strerror(rc);
            else detectionStarted = true;
        }
        pthread_attr_destroy(&attr);
    }
    if (error.empty()) {
        rc = pthread_create(&analytics, nullptr, analyticsThread, &job);
        if (rc != 0) error = std::string("pthread_create analytics: ") + std::strerror(rc);
        else analyticsStarted = true;
    }
    sem_post(&job.detectionJobs);
    sem_post(&job.analyticsJobs);
    if (detectionStarted) pthread_join(detection, nullptr);
    if (analyticsStarted) pthread_join(analytics, nullptr);
    sem_destroy(&job.detectionJobs);
    sem_destroy(&job.analyticsJobs);
    return error;
}

int runService() {
    ds::graph::PosixRuntime runtime;
    std::string error;
    const bool started = runtime.start([](const ds::graph::RuntimeEvent& event) {
        writeEvent(QJsonObject{{"event", QString::fromStdString(event.type)},
                               {"detail", QString::fromStdString(event.detail)},
                               {"value", event.value}});
    }, error);
    if (!started) {
        writeEvent(QJsonObject{{"event", "service.error"}, {"detail", QString::fromStdString(error)}});
        return 3;
    }
    writeEvent(QJsonObject{{"event", "service.ready"}, {"pid", static_cast<qint64>(getpid())}});

    ds::graph::GraphModel latest;
    QByteArray pending;
    char buffer[65536];
    while (!shutdownRequested) {
        pollfd input{STDIN_FILENO, POLLIN, 0};
        // With a snapshot pending, only look for graph updates that were already sent before the signal.
        const int ready = poll(&input, 1, snapshotRequested ? 0 : 100);
        if (ready < 0 && errno == EINTR) continue;
        if (ready < 0) break;
        if (ready == 0) {
            if (snapshotRequested) {
                snapshotRequested = 0;
                QString saveError;
                const bool saved = ds::graph::saveJsonFile(latest, snapshotPath(), saveError);
                writeEvent(QJsonObject{{"event", saved ? "snapshot.exported" : "snapshot.failed"},
                                       {"detail", saved ? snapshotPath() : saveError}});
            }
            continue;
        }
        const ssize_t n = read(STDIN_FILENO, buffer, sizeof(buffer));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;  // the GUI closed the pipe (or has gone): finish
        pending.append(buffer, static_cast<int>(n));
        for (int end = static_cast<int>(pending.indexOf('\n')); end >= 0; end = static_cast<int>(pending.indexOf('\n'))) {
            const QByteArray line = pending.left(end);
            pending.remove(0, end + 1);
            const auto document = QJsonDocument::fromJson(line);
            ds::graph::GraphModel model;
            QString parseError;
            if (!document.isObject() || !ds::graph::fromJson(document.object().value("graph").toObject(), model, parseError)) {
                writeEvent(QJsonObject{{"event", "service.error"},
                                       {"detail", parseError.isEmpty() ? QString("Malformed graph update ignored.") : parseError}});
                continue;
            }
            latest = model;
            runtime.submit(latest);
        }
        if (pending.size() > ds::protocol::MaxMessageBytes) pending.clear();
    }
    runtime.stop();  // joins both pthreads
    writeEvent(QJsonObject{{"event", "service.stopped"}});
    return 0;
}
}  // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    Q_UNUSED(app);
    const bool service = argc > 1 && std::strcmp(argv[1], "--service") == 0;
    installHandlers(service);
    if (service) return runService();

    QTextStream in(stdin), out(stdout);
    QJsonObject response;
    response["ok"] = false;

    const QString line = in.readLine(ds::protocol::MaxMessageBytes + 1);
    if (line.isNull()) {
        response["error"] = "No request received on worker stdin.";
        out << QJsonDocument(response).toJson(QJsonDocument::Compact) << Qt::endl;
        return 2;
    }
    if (line.size() > ds::protocol::MaxMessageBytes) {
        response["error"] = "Request exceeded 1 MiB limit";
        out << QJsonDocument(response).toJson(QJsonDocument::Compact) << Qt::endl;
        return 2;
    }

    QJsonParseError parseError;
    const auto requestDoc = QJsonDocument::fromJson(line.toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !requestDoc.isObject()) {
        // D13: say what is wrong instead of a generic message.
        response["error"] = parseError.error != QJsonParseError::NoError
            ? QString("Invalid JSON request: %1 at offset %2.").arg(parseError.errorString()).arg(parseError.offset)
            : QString("The top-level JSON value must be an object.");
        out << QJsonDocument(response).toJson(QJsonDocument::Compact) << Qt::endl;
        return 2;
    }

    const auto requestObject = requestDoc.object();
    if (!requestObject.value("graph").isObject()) {
        response["error"] = "Request must contain a \"graph\" object.";
        out << QJsonDocument(response).toJson(QJsonDocument::Compact) << Qt::endl;
        return 2;
    }
    const QString mode = requestObject.value("mode").toString("dfs");
    if (mode != "dfs" && mode != "matrix") {
        response["error"] = "Unknown detection mode '" + mode + "'. Use \"dfs\" or \"matrix\".";
        out << QJsonDocument(response).toJson(QJsonDocument::Compact) << Qt::endl;
        return 2;
    }

    ds::graph::GraphModel model;
    QString error;
    if (!ds::graph::fromJson(requestObject.value("graph").toObject(), model, error)) {
        response["error"] = error;
        out << QJsonDocument(response).toJson(QJsonDocument::Compact) << Qt::endl;
        return 2;
    }

    Job job;
    job.model = std::move(model);
    job.matrix = mode == "matrix";
    const std::string threadError = runThreads(job);
    if (!threadError.empty()) {
        response["error"] = "Unable to run the detection and analytics pthreads: " + QString::fromStdString(threadError);
        out << QJsonDocument(response).toJson(QJsonDocument::Compact) << Qt::endl;
        return 3;
    }
    if (snapshotRequested) {
        QString saveError;
        job.result["snapshot_exported"] = ds::graph::saveJsonFile(job.model, snapshotPath(), saveError);
    }
    job.result["analytics"] = job.analytics;
    out << QJsonDocument(job.result).toJson(QJsonDocument::Compact) << Qt::endl;
    return job.exitCode;
}

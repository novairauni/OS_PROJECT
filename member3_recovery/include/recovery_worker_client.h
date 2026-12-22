#pragma once
#include <QJsonObject>
#include <QString>
#include <atomic>
namespace ds::recovery {
struct WorkerReply { bool ok{}; int exitCode{-1}; QString error; QJsonObject result; long workerPid{-1}; long processGroupId{-1}; double elapsedMilliseconds{}; bool wasCancelled{}; bool childReaped{}; bool remainingWorkers{}; };
class RecoveryWorkerClient { public: static WorkerReply run(const QString& executable, const QJsonObject& request, int timeoutMs=10000,const std::atomic<bool>* cancel=nullptr); };
}

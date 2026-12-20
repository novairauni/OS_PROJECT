#pragma once
#include <QString>
#include <QJsonObject>
namespace ds::graph {
struct WorkerReply { bool ok{false}; QJsonObject result; QString error; int exitCode{-1}; };
class GraphWorkerClient {
public:
    static WorkerReply run(const QString& executablePath,const QJsonObject& request,int timeoutMs=5000);
};
}

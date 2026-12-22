#pragma once
#include <QJsonObject>
#include <QString>
namespace ds::banker { struct WorkerReply{bool ok{false};QJsonObject result;QString error;int exitCode{-1};}; class BankerWorkerClient{public:static WorkerReply run(const QString&path,const QJsonObject&request,int timeoutMs=5000);}; }

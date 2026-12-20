#pragma once
#include "graph_model.h"
#include <QJsonObject>
#include <QJsonArray>
#include <QtGlobal>
#include <QString>
#include <vector>

namespace ds::graph {
class IncidentRecorder {
public:
    void clear();
    void append(const QString& eventName,const GraphModel& model,const QJsonObject& detectionReport={});
    std::size_t size() const;
    bool empty() const;
    QJsonObject eventAt(std::size_t index) const;
    QJsonObject toJson() const;
    bool save(const QString& path,QString& error) const;
    bool load(const QString& path,QString& error);
private:
    QJsonArray events_;
    quint64 nextSequence_{1};
};
}

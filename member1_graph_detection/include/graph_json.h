#pragma once
#include "graph_model.h"
#include <QJsonObject>
#include <QString>
namespace ds::graph {
QJsonObject toJson(const GraphModel& model);
bool fromJson(const QJsonObject& json, GraphModel& model, QString& error);
bool saveJsonFile(const GraphModel& model, const QString& path, QString& error);
bool loadJsonFile(const QString& path, GraphModel& model, QString& error);
}

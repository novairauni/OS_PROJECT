#pragma once
#include "recovery_model.h"
#include <QJsonObject>
namespace ds::recovery {
QJsonObject inputToJson(const Input&);
bool inputFromJson(const QJsonObject&, Input&, std::string&);
QJsonObject selectionToJson(const Selection&);
QJsonObject resultToJson(const Result&);
QJsonObject stateToJson(const ResourceSnapshot&);
bool stateFromJson(const QJsonObject&, ResourceSnapshot&, std::string&);
}

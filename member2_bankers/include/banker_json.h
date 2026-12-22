#pragma once
#include "banker_engine.h"
#include <QJsonObject>
namespace ds::banker { bool stateFromJson(const QJsonObject&,State&,std::string&); QJsonObject stateToJson(const State&); QJsonObject safetyToJson(const SafetyResult&); QJsonObject requestToJson(const RequestResult&); }

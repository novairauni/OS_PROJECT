#include "incident_recorder.h"
#include "graph_json.h"
#include <QDateTime>
#include <algorithm>
#include <cmath>
#include <QFile>
#include <QJsonDocument>
#include <QJsonParseError>
namespace ds::graph {
void IncidentRecorder::clear(){events_=QJsonArray{};nextSequence_=1;}
void IncidentRecorder::append(const QString&name,const GraphModel&model,const QJsonObject&report){QJsonObject event;event["sequence"]=static_cast<qint64>(nextSequence_++);event["timestamp_utc"]=QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);event["event"]=name;event["graph"]=ds::graph::toJson(model);event["detection_report"]=report;events_.append(event);}
std::size_t IncidentRecorder::size()const{return static_cast<std::size_t>(events_.size());}
bool IncidentRecorder::empty()const{return events_.isEmpty();}
QJsonObject IncidentRecorder::eventAt(std::size_t i)const{if(i>=size())return {};return events_.at(static_cast<int>(i)).toObject();}
QJsonObject IncidentRecorder::toJson()const{QJsonObject root;root["incident_schema_version"]=1;root["project"]="Deadlock Studio";root["owner_module"]="member1_graph_detection";root["events"]=events_;return root;}
bool IncidentRecorder::save(const QString&path,QString&error)const{QFile file(path);if(!file.open(QIODevice::WriteOnly|QIODevice::Truncate)){error=file.errorString();return false;}const QByteArray data=QJsonDocument(toJson()).toJson(QJsonDocument::Indented);if(file.write(data)!=data.size()){error=file.errorString();return false;}return true;}
bool IncidentRecorder::load(const QString&path,QString&error){QFile file(path);if(!file.open(QIODevice::ReadOnly)){error=file.errorString();return false;}QJsonParseError parseError;const auto doc=QJsonDocument::fromJson(file.readAll(),&parseError);if(parseError.error!=QJsonParseError::NoError){error=parseError.errorString();return false;}if(!doc.isObject()){error="The top-level JSON value must be an object.";return false;}const auto root=doc.object();if(root.value("incident_schema_version").toInt()!=1||!root.value("events").isArray()){error="Unsupported incident format or missing events array.";return false;}QJsonArray validated;quint64 seq=1;qint64 previous=0;int index=0;for(const auto&value:root.value("events").toArray()){if(!value.isObject()){error=QString("Incident event %1 is not a JSON object.").arg(index);return false;}const auto event=value.toObject();
 // D14: sequences must be whole numbers >= 1 and strictly increasing, so a reordered, duplicated or negative timeline is rejected instead of replayed.
 {const auto sv=event.value("sequence");const double d=sv.toDouble(-1);if(!sv.isDouble()||d<1||d!=std::floor(d)||d>9007199254740991.0){error=QString("Incident event %1: \"sequence\" must be a whole number >= 1.").arg(index);return false;}const qint64 s=static_cast<qint64>(d);if(s<=previous){error=QString("Incident event %1: sequence %2 is not greater than the previous sequence %3 (events are out of order or duplicated).").arg(index).arg(s).arg(previous);return false;}previous=s;}++index;if(!event.value("graph").isObject()||event.value("event").toString().isEmpty()){error="Incident contains an event without a graph snapshot or event name.";return false;}GraphModel snapshot;QString graphError;if(!fromJson(event.value("graph").toObject(),snapshot,graphError)){error="Incident contains an invalid graph snapshot: "+graphError;return false;}validated.append(event);seq=std::max(seq,static_cast<quint64>(event.value("sequence").toInteger())+1);}events_=validated;nextSequence_=seq;return true;}
}

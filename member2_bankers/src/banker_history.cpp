#include "banker_history.h"
#include "banker_json.h"
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonParseError>

namespace ds::banker {
bool BankerHistoryRecorder::record(const QString& event, const State& state,
                                   const QJsonObject& details, QString& error) {
    if (!recording_) {
        error.clear();
        return true;
    }
    if (event.trimmed().isEmpty()) {
        error = "History event name cannot be empty.";
        return false;
    }
    std::string validationError;
    if (!validate(state, validationError)) {
        error = QString::fromStdString("History snapshot rejected: " + validationError);
        return false;
    }

    QJsonObject item;
    item["sequence"] = nextSequence_++;
    item["timestamp_utc"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    item["event"] = event;
    item["snapshot_version"] = static_cast<qint64>(state.version);
    item["state"] = stateToJson(state);
    item["details"] = details;
    events_.append(item);
    error.clear();
    return true;
}

bool BankerHistoryRecorder::save(const QString& path, QString& error) const {
    QJsonObject root;
    root["history_schema_version"] = 1;
    root["module"] = "banker";
    root["events"] = events_;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        error = file.errorString();
        return false;
    }
    const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(data) != data.size()) {
        error = file.errorString();
        return false;
    }
    error.clear();
    return true;
}

bool BankerHistoryRecorder::load(const QString& path, QString& error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = file.errorString();
        return false;
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        error = "Invalid Banker history JSON: " + parseError.errorString();
        return false;
    }
    if (!document.isObject()) {
        error = "Invalid Banker history JSON: the top-level value must be an object.";
        return false;
    }
    const auto root = document.object();
    if (root.value("history_schema_version").toInt() != 1 ||
        root.value("module").toString() != "banker" ||
        !root.value("events").isArray()) {
        error = "Unsupported Banker history schema or missing events.";
        return false;
    }

    QJsonArray validated;
    qint64 expectedSequence = 1;
    std::uint64_t previousVersion = 0;
    for (const auto& value : root.value("events").toArray()) {
        const auto item = value.toObject();
        if (item.value("sequence").toInteger() != expectedSequence ||
            item.value("event").toString().isEmpty() ||
            !item.value("state").isObject()) {
            error = "History sequence, event name or state snapshot is invalid.";
            return false;
        }
        State snapshot;
        std::string validationError;
        if (!stateFromJson(item.value("state").toObject(), snapshot, validationError)) {
            error = "History contains an invalid state: " + QString::fromStdString(validationError);
            return false;
        }
        // D14: the recorded snapshot_version must match the state it describes, and versions may
        // stay equal (e.g. a safety check) but must never go backwards.
        const auto recorded = item.value("snapshot_version");
        if (!recorded.isDouble() || recorded.toDouble() != static_cast<double>(snapshot.version)) {
            error = QString("History event %1: snapshot_version does not match the version of its state (%2).")
                        .arg(expectedSequence).arg(static_cast<qulonglong>(snapshot.version));
            return false;
        }
        if (snapshot.version < previousVersion) {
            error = QString("History event %1: state version %2 is older than the previous event's version %3 (events are out of order).")
                        .arg(expectedSequence).arg(static_cast<qulonglong>(snapshot.version)).arg(static_cast<qulonglong>(previousVersion));
            return false;
        }
        previousVersion = snapshot.version;
        validated.append(item);
        ++expectedSequence;
    }
    events_ = validated;
    nextSequence_ = expectedSequence;
    error.clear();
    return true;
}

QJsonObject BankerHistoryRecorder::eventAt(int index) const {
    if (index < 0 || index >= events_.size()) return {};
    return events_.at(index).toObject();
}
}

#pragma once
#include "banker_engine.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

namespace ds::banker {
class BankerHistoryRecorder {
public:
    void start() noexcept { recording_ = true; }
    void stop() noexcept { recording_ = false; }
    bool isRecording() const noexcept { return recording_; }
    bool record(const QString& event, const State& state, const QJsonObject& details, QString& error);
    bool save(const QString& path, QString& error) const;
    bool load(const QString& path, QString& error);
    int size() const noexcept { return events_.size(); }
    QJsonObject eventAt(int index) const;
    void clear() { events_ = QJsonArray{}; nextSequence_ = 1; }
private:
    bool recording_{true};
    qint64 nextSequence_{1};
    QJsonArray events_;
};
}

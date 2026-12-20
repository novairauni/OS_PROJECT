#pragma once
#include <QObject>
#include <QString>
#include <QTimer>
#include <functional>
namespace ds::graph {
class SignalBridge : public QObject {
    Q_OBJECT
public:
    explicit SignalBridge(QObject* parent=nullptr);
    void setSnapshotCallback(std::function<void()> callback);
    void setShutdownCallback(std::function<void()> callback);
    static bool install(QString& error);
private slots:
    void pollSignals();
private:
    QTimer timer_;
    std::function<void()> snapshotCallback_,shutdownCallback_;
};
}

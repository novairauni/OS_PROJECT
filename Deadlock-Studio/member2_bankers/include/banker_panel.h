#pragma once
#include <QWidget>
#include <QJsonObject>
#include <atomic>
#include <map>
#include <signal.h>
#include "banker_engine.h"
#include "banker_history.h"
class QLabel;class QLineEdit;class QComboBox;class QTableWidget;class QTableWidgetItem;class QPlainTextEdit;class QPushButton;class QThread;class QSlider;class QChartView;
namespace ds::banker {
class BankerPanel:public QWidget{
 Q_OBJECT
public:explicit BankerPanel(QWidget*parent=nullptr);~BankerPanel()override;const State& state() const { return state_; }

signals:void activity(const QString&);void stateChanged(int processes,int resources,int available,const QString&status);
private slots:void loadDefault();void loadUnsafe();void runSafety();void submitRequest();void updateNeed();void runBenchmark();void startHistoryRecording();void stopHistoryRecording();void exportHistory();void loadHistory();void stepHistory(int index);void stepHistoryBack();void stepHistoryForward();void returnToLive();
private:bool readState(State&,QString&);QJsonObject makeWorkerRequest(const QString& operation, const State& state, int processId = -1, const std::vector<int>& request = std::vector<int>{}) const;void runWorker(const QJsonObject&,const QString&);void displaySafety(const QJsonObject&);void displayRequest(const QJsonObject&);void refreshStateTable();void setBusy(bool);void startFifoListener();void stopFifoListener();void pollSignalFlag();void importGraphSnapshot(const QJsonObject& graph,const QString& event,const QJsonObject& detectionReport);void publishSnapshotToRecovery();void updateRecoveryMetadata(const QJsonObject& graph);void addRecoveryMetadata(QJsonObject& payload,const State& state) const;void importRecoveryUpdate(const QJsonObject& payload);void recordHistory(const QString& event,const QJsonObject& details = QJsonObject{});void refreshHistoryControls();void renderHistoryEvent(int index);
 QTableWidget*table_{};QLineEdit*totalEdit_{};QLineEdit*availableEdit_{};QComboBox*processBox_{};QLineEdit*requestEdit_{};QPlainTextEdit*trace_{};QLabel*status_{};QLabel*version_{};QLabel*historyStatus_{};QPlainTextEdit*historyView_{};QSlider*historySlider_{};QPushButton*historyStartButton_{};QPushButton*historyStopButton_{};QPushButton*historyPrevButton_{};QPushButton*historyNextButton_{};QPushButton*historyExportButton_{};QPushButton*historyLoadButton_{};QPushButton*historyLiveButton_{};QPushButton*safetyButton_{};QPushButton*requestButton_{};QPushButton*benchmarkButton_{};QChartView*chartView_{};QChartView*resourceChartView_{};QChartView*requestChartView_{};QChartView*checksChartView_{};Metrics sessionMetrics_{};BankerHistoryRecorder history_;int replayIndex_{-1};QThread*workerThread_{};QThread*benchmarkThread_{};QThread*fifoThread_{};std::atomic<bool>fifoStop_{false};int fifoFd_{-1};int graphFifoFd_{-1};int recoveryFifoFd_{-1};bool ownsEventsFifo_{false};bool ownsGraphFifo_{false};bool ownsRecoveryFifo_{false};struct sigaction previousUsr2_{};bool signalInstalled_{false};State state_;qint64 lastGraphModelVersion_{0};QString lastGraphStructureKey_;std::map<int,int> graphPriorities_;std::map<int,QJsonObject> graphResourceFlags_;
};
}

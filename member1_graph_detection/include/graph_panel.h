#pragma once
#include "module_interface.h"
#include "graph_model.h"
#include "deadlock_detector.h"
#include "fifo_manager.h"
#include "graph_service_client.h"
#include "graph_canvas.h"
#include "incident_recorder.h"
#include <QWidget>
#include <QJsonObject>
#include <QThread>
#include <QTimer>
#include <QComboBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QTreeWidget>
#include <QPushButton>
#include <QProgressBar>
#include <memory>
#include <atomic>
namespace ds::graph {
class GraphPanel final : public QWidget, public ModuleInterface {
    Q_OBJECT
public:
    explicit GraphPanel(QWidget* parent=nullptr);
    ~GraphPanel() override;
    bool initialize() override;
    void start() override;
    void stop() override;
    QWidget* getPanel() override{return this;}
    bool isRunning()const override{return running_;}
    const GraphModel& model()const{return model_;}
    bool requestWorkerSnapshot();  // SIGUSR1: ask graph_engine_worker to export its graph snapshot
    void applyRecoverySnapshot(const QJsonObject& graph,const QJsonObject& report);
signals:
    void activity(QString message);
    void graphSummaryChanged(int processes,int resources,int edges,QString status);
private slots:
    void addProcess();void addResource();void connectEdge();void deleteSelected();void detect();void loadScenario(int index);void saveScenario();void openScenario();void resetGraph();void refreshLists();void toggleRecording();void replayIncident();void replayStep();void stopReplay();void exportIncident();void importIncident();void editSelected();
private:
    bool startService(QString&error);void submitToService();void handleServiceEvent(const QJsonObject&event);
    void buildUi();void setModel(GraphModel model);void log(const QString&message);void showDetectionResult(const QJsonObject&result);void runFallbackDetection();void publishSnapshot(const QString&event);void recordIncidentEvent(const QString&event);void applyReplayEvent(std::size_t index);
    GraphModel model_;GraphCanvas*canvas_{};QTreeWidget*processList_{};QTreeWidget*resourceList_{};QTreeWidget*edgeList_{};QComboBox*scenarioBox_{};QLabel*statusLabel_{};QLabel*inspectorDetails_{};QLabel*metricLabel_{};QPlainTextEdit*resultView_{};QPlainTextEdit*activityView_{};QProgressBar*progress_{};QPushButton*detectButton_{};QPushButton*recordButton_{};QLabel*timelineCount_{};QTimer replayTimer_;
    FifoManager fifos_;GraphServiceClient service_;int serviceRestarts_{0};IncidentRecorder recorder_;bool running_{false};bool recording_{false};bool replaying_{false};std::size_t replayIndex_{0};GraphModel liveModelBeforeReplay_;QJsonObject liveDetectionBeforeReplay_;QThread*workerThread_{};QThread*recoveryListenerThread_{};std::atomic<bool>recoveryListenerStop_{false};int recoveryListenerFd_{-1};std::vector<std::string> highlightedCycle_;std::vector<std::size_t> highlightedCycleEdges_;QJsonObject lastDetection_;
};
}

#pragma once
#include "incident_process_group.h"
#include "incident_simulation.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>
#include <QWidget>
#include <atomic>
#include <functional>
#include <vector>
class QChartView;
class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;
class QThread;
namespace ds::graph { class GraphCanvas; }

namespace ds::incident {
// Section 5 extra feature: Incident Replay & Smart Recovery Simulator.
class IncidentSimulatorPanel final : public QWidget {
    Q_OBJECT
public:
    explicit IncidentSimulatorPanel(std::function<graph::GraphModel()> liveGraph, QWidget* parent = nullptr);
    ~IncidentSimulatorPanel() override;
    void shutdown();  // cancels and reaps this incident's workers; safe to call more than once
signals:
    void activity(const QString& message);
private slots:
    void createIncident();
    void startSimulation();
    void pause();
    void resume();
    void stepForward();
    void stopSimulation();
    void replayIncident();
    void exportReport();
    void runExperiment();
private:
    enum class Mode { Empty, Created, Running, Paused, Finished, Stopped, Replaying, ReplayPaused };
    struct Recorded { QString time; TimelineEvent event; };
    void buildUi();
    void setMode(Mode mode);
    bool startWorkers();
    void tick();
    void advance();
    void finishWorkers(const QString& eventName, const QString& detail);
    void record(const TimelineEvent& event);
    void recordIncident(const QString& eventName, const QString& detail);
    void clearTimelineView();
    void appendRow(int index);
    void showTimelineEvent(int index);
    void refreshWorkers();
    QString workerExecutable() const;
    QString groupSummary() const;
    QJsonObject reportJson() const;
    QString reportMarkdown() const;

    std::function<graph::GraphModel()> liveGraph_;
    IncidentSimulation simulation_;
    IncidentProcessGroup workers_;
    CleanupReport cleanup_;
    bool hasCleanup_{false};
    std::vector<Recorded> timeline_;
    int replayIndex_{0};
    Mode mode_{Mode::Empty};
    Mode modeBeforeReplay_{Mode::Empty};
    QTimer timer_;
    QString incidentId_, sourceName_, strategyName_;

    QLabel* status_{};
    QLabel* groupLabel_{};
    QComboBox* sourceBox_{};
    QComboBox* strategyBox_{};
    QPushButton* createButton_{};
    QPushButton* startButton_{};
    QPushButton* pauseButton_{};
    QPushButton* resumeButton_{};
    QPushButton* stepButton_{};
    QPushButton* stopButton_{};
    QPushButton* replayButton_{};
    QPushButton* exportButton_{};
    graph::GraphCanvas* canvas_{};
    QPlainTextEdit* detail_{};
    QTableWidget* timelineTable_{};
    QTableWidget* workerTable_{};
    QPushButton* experimentButton_{};
    QLabel* experimentStatus_{};
    QTableWidget* experimentTable_{};
    QChartView* experimentChart_{};
    QThread* experimentThread_{};
    std::atomic<bool> experimentStop_{false};
};
}

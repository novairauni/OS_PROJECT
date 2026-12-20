#include "incident_simulator_panel.h"
#include "banker_json.h"
#include "experiment_chart.h"
#include "graph_canvas.h"
#include "graph_json.h"
#include "scenario_library.h"
#include "studio_style.h"
#include "worker_group_experiment.h"
#include <QAbstractItemView>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QLabel>
#include <QMessageBox>
#include <QMetaObject>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStringList>
#include <QTableWidget>
#include <QThread>
#include <QVBoxLayout>
#include <utility>
#include <sys/wait.h>

namespace ds::incident {
namespace {
constexpr int StepIntervalMs = 900;

QTableWidget* makeTable(const QStringList& headers) {
    auto* table = new QTableWidget(0, static_cast<int>(headers.size()));
    table->setHorizontalHeaderLabels(headers);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->verticalHeader()->setVisible(false);
    table->setAlternatingRowColors(true);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    return table;
}

void setRow(QTableWidget* table, int row, const QStringList& values) {
    for (int column = 0; column < values.size(); ++column) table->setItem(row, column, new QTableWidgetItem(values[column]));
}

QString text(const std::string& value) { return QString::fromStdString(value); }
QString number(double value) { return QString::number(value, 'f', 3); }
QString processId(pid_t pid) { return QString::number(static_cast<qlonglong>(pid)); }

QJsonArray idArray(const std::vector<int>& ids) {
    QJsonArray array;
    for (const int id : ids) array.append(id);
    return array;
}

QString joined(const std::vector<int>& values) {
    QStringList parts;
    for (const int value : values) parts << QString::number(value);
    return parts.join(" ");
}
}

IncidentSimulatorPanel::IncidentSimulatorPanel(std::function<graph::GraphModel()> liveGraph, QWidget* parent)
    : QWidget(parent), liveGraph_(std::move(liveGraph)) {
    buildUi();
    timer_.setInterval(StepIntervalMs);
    connect(&timer_, &QTimer::timeout, this, &IncidentSimulatorPanel::tick);
    setMode(Mode::Empty);
}

IncidentSimulatorPanel::~IncidentSimulatorPanel() { shutdown(); }

void IncidentSimulatorPanel::shutdown() {
    timer_.stop();
    experimentStop_ = true;
    if (experimentThread_) experimentThread_->wait();
    if (workers_.aliveCount() > 0) workers_.cancel();
}

void IncidentSimulatorPanel::buildUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 18);
    root->setSpacing(12);
    status_ = new ui::StatusPill("NO INCIDENT");
    root->addLayout(ui::pageHeader("Incident Simulator",
                                   "Run one whole incident step by step: graph, detection, Banker decisions and recovery. It works on a copy, so your live pages never change.",
                                   status_));
    root->addWidget(ui::stepGuide({"Choose a graph and create the incident", "Start the simulation", "Pause, step or stop it at any time", "Replay it or export the report"}));

    auto* setup = new QHBoxLayout;
    setup->setSpacing(8);
    sourceBox_ = new QComboBox;
    sourceBox_->addItem("Current graph from the Graph page", QString());
    for (const auto& scenario : graph::ScenarioLibrary::list()) sourceBox_->addItem("Sample: " + text(scenario.name), text(scenario.id));
    strategyBox_ = new QComboBox;
    strategyBox_->addItem("Minimum Recovery Cost");
    strategyBox_->addItem("Maximum Resource Release per Cost");
    createButton_ = new QPushButton("Create Incident");
    replayButton_ = new QPushButton("Replay Incident");
    exportButton_ = new QPushButton("Export Report");
    setup->addWidget(ui::fieldLabel("Graph"));
    setup->addWidget(sourceBox_);
    setup->addWidget(ui::fieldLabel("Victim strategy"));
    setup->addWidget(strategyBox_);
    setup->addWidget(createButton_);
    setup->addStretch();
    setup->addWidget(replayButton_);
    setup->addWidget(exportButton_);
    root->addLayout(setup);

    auto* controls = new QHBoxLayout;
    controls->setSpacing(8);
    startButton_ = new QPushButton("Start Simulation");
    startButton_->setObjectName("primaryButton");
    pauseButton_ = new QPushButton("Pause");
    resumeButton_ = new QPushButton("Resume");
    stepButton_ = new QPushButton("Step Forward");
    stopButton_ = new QPushButton("Stop Simulation");
    for (auto* button : {startButton_, pauseButton_, resumeButton_, stepButton_, stopButton_}) controls->addWidget(button);
    groupLabel_ = ui::note("No worker group is running.");
    controls->addSpacing(12);
    controls->addWidget(groupLabel_, 1);
    root->addLayout(controls);

    auto* pages = ui::tabs();
    root->addWidget(pages, 1);

    auto* simulationPage = ui::tabPage(pages, "Simulation");
    auto* split = new QSplitter(Qt::Horizontal);
    split->setChildrenCollapsible(false);
    QFrame* graphFrame = nullptr;
    auto* graphLayout = ui::card(graphFrame, "Incident graph", "Deadlocked processes are highlighted.");
    canvas_ = new graph::GraphCanvas;
    canvas_->setMinimumSize(360, 300);
    graphLayout->addWidget(canvas_, 1);
    split->addWidget(graphFrame);
    QFrame* timelineFrame = nullptr;
    auto* timelineLayout = ui::card(timelineFrame, "Timeline", "Select a row to see the state at that moment.");
    timelineTable_ = makeTable({"#", "Module", "Event", "What happened"});
    timelineTable_->setMinimumHeight(220);
    timelineLayout->addWidget(timelineTable_, 1);
    split->addWidget(timelineFrame);
    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 1);
    simulationPage->addWidget(split, 1);
    detail_ = new QPlainTextEdit;
    detail_->setObjectName("evidence");
    detail_->setReadOnly(true);
    detail_->setMinimumHeight(130);
    detail_->setPlaceholderText("The selected event and the allocation table appear here.");
    simulationPage->addWidget(detail_);

    auto* groupPage = ui::tabPage(pages, "Worker group");
    groupPage->addWidget(ui::note("Each simulated process has its own worker process. All workers of the incident share one process group, so they are paused, resumed, cancelled and reaped together."));
    workerTable_ = makeTable({"Simulated process", "PID", "Process group", "State"});
    groupPage->addWidget(workerTable_, 1);

    auto* experimentPage = ui::tabPage(pages, "Workers vs time");
    auto* experimentBar = new QHBoxLayout;
    experimentButton_ = new QPushButton("Run experiment");
    experimentButton_->setObjectName("primaryButton");
    experimentStatus_ = ui::note("Measures how long it takes to cancel and to clean up groups of 1 to 64 workers.");
    experimentBar->addWidget(experimentStatus_, 1);
    experimentBar->addWidget(experimentButton_);
    experimentPage->addLayout(experimentBar);
    experimentChart_ = ui::experimentChartView();
    experimentPage->addWidget(experimentChart_, 1);
    experimentTable_ = makeTable({"Workers", "Cancellation time (ms)", "Cleanup time (ms)", "Every worker reaped"});
    experimentTable_->setMinimumHeight(150);
    experimentPage->addWidget(experimentTable_);

    connect(createButton_, &QPushButton::clicked, this, &IncidentSimulatorPanel::createIncident);
    connect(startButton_, &QPushButton::clicked, this, &IncidentSimulatorPanel::startSimulation);
    connect(pauseButton_, &QPushButton::clicked, this, &IncidentSimulatorPanel::pause);
    connect(resumeButton_, &QPushButton::clicked, this, &IncidentSimulatorPanel::resume);
    connect(stepButton_, &QPushButton::clicked, this, &IncidentSimulatorPanel::stepForward);
    connect(stopButton_, &QPushButton::clicked, this, &IncidentSimulatorPanel::stopSimulation);
    connect(replayButton_, &QPushButton::clicked, this, &IncidentSimulatorPanel::replayIncident);
    connect(exportButton_, &QPushButton::clicked, this, &IncidentSimulatorPanel::exportReport);
    connect(experimentButton_, &QPushButton::clicked, this, &IncidentSimulatorPanel::runExperiment);
    connect(timelineTable_, &QTableWidget::itemSelectionChanged, this, [this] { showTimelineEvent(timelineTable_->currentRow()); });
}

void IncidentSimulatorPanel::setMode(Mode mode) {
    mode_ = mode;
    const bool live = mode == Mode::Running || mode == Mode::Paused;
    const bool replay = mode == Mode::Replaying || mode == Mode::ReplayPaused;
    const bool over = mode == Mode::Finished || mode == Mode::Stopped;
    createButton_->setEnabled(!live && !replay);
    sourceBox_->setEnabled(!live && !replay);
    strategyBox_->setEnabled(!live && !replay);
    startButton_->setEnabled(mode == Mode::Created);
    pauseButton_->setEnabled(mode == Mode::Running || mode == Mode::Replaying);
    resumeButton_->setEnabled(mode == Mode::Paused || mode == Mode::ReplayPaused);
    stepButton_->setEnabled(mode == Mode::Created || mode == Mode::Paused || mode == Mode::ReplayPaused);
    stopButton_->setEnabled(live || replay);
    replayButton_->setEnabled(over);
    exportButton_->setEnabled(over);
    switch (mode) {
    case Mode::Empty: status_->setText("NO INCIDENT"); break;
    case Mode::Created: status_->setText("INCIDENT: READY TO START"); break;
    case Mode::Running: status_->setText("RUNNING"); break;
    case Mode::Paused: status_->setText("INCIDENT: PAUSED"); break;
    case Mode::Finished:
        if (!simulation_.deadlockFound()) status_->setText("FINISHED: NO DEADLOCK");
        else if (simulation_.resolved()) status_->setText("FINISHED: DEADLOCK RESOLVED");
        else status_->setText("CHECK RESULT: DEADLOCK REMAINS");
        break;
    case Mode::Stopped: status_->setText("INCIDENT: STOPPED"); break;
    case Mode::Replaying: status_->setText("REPLAYING"); break;
    case Mode::ReplayPaused: status_->setText("REPLAY PAUSED"); break;
    }
    if (mode == Mode::Running || mode == Mode::Replaying) timer_.start();
    else timer_.stop();
    refreshWorkers();
}

QString IncidentSimulatorPanel::workerExecutable() const {
    return QDir(QCoreApplication::applicationDirPath()).filePath("incident_worker");
}

void IncidentSimulatorPanel::createIncident() {
    const QString scenario = sourceBox_->currentData().toString();
    const graph::GraphModel source = scenario.isEmpty() ? liveGraph_() : graph::ScenarioLibrary::create(scenario.toStdString());
    const auto strategy = strategyBox_->currentIndex() == 0 ? VictimStrategy::MinimumCost : VictimStrategy::MaximumReleasePerCost;
    std::string error;
    if (!simulation_.create(source, strategy, error)) {
        QMessageBox::warning(this, "Create incident", text(error));
        return;
    }
    incidentId_ = QString("incident-%1").arg(QDateTime::currentMSecsSinceEpoch());
    sourceName_ = sourceBox_->currentText();
    strategyName_ = strategyBox_->currentText();
    timeline_.clear();
    hasCleanup_ = false;
    cleanup_ = CleanupReport{};
    clearTimelineView();
    recordIncident("incident.created", QString("Incident created from \"%1\" with %2 processes, %3 resources and %4 edges.")
                                           .arg(sourceName_)
                                           .arg(static_cast<int>(source.processes.size()))
                                           .arg(static_cast<int>(source.resources.size()))
                                           .arg(static_cast<int>(source.edges.size())));
    setMode(Mode::Created);
}

bool IncidentSimulatorPanel::startWorkers() {
    std::vector<std::string> roles;
    for (const auto& process : simulation_.source().processes) roles.push_back("P" + std::to_string(process.id));
    std::string error;
    if (!workers_.start(QFile::encodeName(workerExecutable()).toStdString(), roles, error)) {
        emit activity("Incident workers could not be started: " + text(error));
        QMessageBox::warning(this, "Start simulation", "The incident workers could not be started.\n" + text(error));
        return false;
    }
    recordIncident("simulation.started", QString("%1 workers started in process group %2.").arg(workers_.aliveCount()).arg(processId(workers_.groupId())));
    return true;
}

void IncidentSimulatorPanel::startSimulation() {
    if (mode_ == Mode::Created && startWorkers()) setMode(Mode::Running);
}

void IncidentSimulatorPanel::pause() {
    if (mode_ == Mode::Replaying) {
        setMode(Mode::ReplayPaused);
        return;
    }
    if (mode_ != Mode::Running) return;
    std::string error;
    const bool stopped = workers_.pause(error);
    recordIncident("simulation.paused", stopped ? QString("Simulation paused. The worker group was stopped with SIGSTOP.") : "Simulation paused. " + text(error));
    setMode(Mode::Paused);
}

void IncidentSimulatorPanel::resume() {
    if (mode_ == Mode::ReplayPaused) {
        setMode(Mode::Replaying);
        return;
    }
    if (mode_ != Mode::Paused) return;
    std::string error;
    const bool continued = workers_.resume(error);
    recordIncident("simulation.resumed", continued ? QString("Simulation resumed. The worker group was continued with SIGCONT.") : "Simulation resumed. " + text(error));
    setMode(Mode::Running);
}

void IncidentSimulatorPanel::stepForward() {
    if (mode_ == Mode::Created) {  // start paused, then take exactly one step
        if (!startWorkers()) return;
        std::string error;
        if (!workers_.pause(error)) emit activity("Incident pause: " + text(error));
        setMode(Mode::Paused);
    }
    if (mode_ == Mode::Paused || mode_ == Mode::ReplayPaused) advance();
}

void IncidentSimulatorPanel::tick() {
    if (mode_ == Mode::Running || mode_ == Mode::Replaying) advance();
}

void IncidentSimulatorPanel::advance() {
    if (mode_ == Mode::Replaying || mode_ == Mode::ReplayPaused) {
        const int size = static_cast<int>(timeline_.size());
        if (replayIndex_ < size) appendRow(replayIndex_++);
        if (replayIndex_ >= size) {
            setMode(modeBeforeReplay_);
            emit activity("Incident replay finished.");
        }
        return;
    }
    for (const auto& role : workers_.collectLost())
        recordIncident("worker.lost", "The worker of " + text(role) + " ended unexpectedly and was reaped. The simulation continues.");
    TimelineEvent event = simulation_.step();
    if (event.victimId > 0) {
        std::string error;
        if (workers_.terminateWorker("P" + std::to_string(event.victimId), error)) event.detail += " Its worker process was ended and reaped.";
        else event.detail += " Worker process: " + error;
    }
    record(event);
    if (event.finalStep) {
        finishWorkers("workers.cleaned_up", QString());
        setMode(Mode::Finished);
        return;
    }
    refreshWorkers();
}

void IncidentSimulatorPanel::finishWorkers(const QString& eventName, const QString& detail) {
    cleanup_ = workers_.cancel();
    hasCleanup_ = true;
    recordIncident(eventName, detail.isEmpty() ? groupSummary() : detail + " " + groupSummary());
}

void IncidentSimulatorPanel::stopSimulation() {
    if (mode_ == Mode::Replaying || mode_ == Mode::ReplayPaused) {
        while (replayIndex_ < static_cast<int>(timeline_.size())) appendRow(replayIndex_++);
        setMode(modeBeforeReplay_);
        return;
    }
    if (mode_ != Mode::Running && mode_ != Mode::Paused) return;
    timer_.stop();
    finishWorkers("simulation.stopped", "Simulation stopped by the user.");
    setMode(Mode::Stopped);
}

void IncidentSimulatorPanel::replayIncident() {
    if (timeline_.empty() || (mode_ != Mode::Finished && mode_ != Mode::Stopped)) return;
    modeBeforeReplay_ = mode_;
    replayIndex_ = 0;
    clearTimelineView();
    setMode(Mode::Replaying);
    emit activity("Incident replay started. No workers run during a replay.");
    advance();
}

QString IncidentSimulatorPanel::groupSummary() const {
    if (!hasCleanup_) return "The worker group was not cancelled yet.";
    QString summary = QString("%1 workers cancelled in %2 ms and cleaned up in %3 ms. Reaped: %4. Group empty: %5.")
                          .arg(cleanup_.workers)
                          .arg(number(cleanup_.cancellationMs))
                          .arg(number(cleanup_.cleanupMs))
                          .arg(cleanup_.reaped)
                          .arg(QString(cleanup_.groupEmpty ? "yes" : "no"));
    if (cleanup_.escalated) summary += " SIGKILL was needed.";
    return summary;
}

void IncidentSimulatorPanel::recordIncident(const QString& eventName, const QString& detail) {
    TimelineEvent event;
    if (!timeline_.empty()) event = timeline_.back().event;  // keep the state shown at this moment
    else event.graph = simulation_.source();
    event.module = "incident";
    event.event = eventName.toStdString();
    event.detail = detail.toStdString();
    event.victimId = -1;
    event.finalStep = false;
    record(event);
}

void IncidentSimulatorPanel::record(const TimelineEvent& event) {
    timeline_.push_back(Recorded{QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs), event});
    appendRow(static_cast<int>(timeline_.size()) - 1);
    emit activity("Incident: " + text(event.detail));
}

void IncidentSimulatorPanel::clearTimelineView() {
    const QSignalBlocker block(timelineTable_);
    timelineTable_->setRowCount(0);
    detail_->clear();
}

void IncidentSimulatorPanel::appendRow(int index) {
    const auto& event = timeline_[static_cast<std::size_t>(index)].event;
    {
        const QSignalBlocker block(timelineTable_);
        const int row = timelineTable_->rowCount();
        timelineTable_->insertRow(row);
        setRow(timelineTable_, row, {QString::number(index + 1), text(event.module), text(event.event), text(event.detail)});
        timelineTable_->setCurrentCell(row, 0);
        timelineTable_->scrollToBottom();
    }
    showTimelineEvent(index);
}

void IncidentSimulatorPanel::showTimelineEvent(int index) {
    if (index < 0 || index >= static_cast<int>(timeline_.size())) return;
    const auto& recorded = timeline_[static_cast<std::size_t>(index)];
    const auto& event = recorded.event;
    std::vector<std::string> highlighted;
    for (const int id : event.deadlockedProcessIds) highlighted.push_back("P:" + std::to_string(id));
    canvas_->setGraph(event.graph, highlighted);
    QString details = recorded.time + "  " + text(event.event) + "\n" + text(event.detail) + "\n";
    const auto& state = event.state;
    if (!state.processIds.empty()) {
        details += "\nResources:  " + joined(state.resourceIds) + "\nAvailable:  " + joined(state.available) + "\n\nProcess   Allocation | Request\n";
        for (std::size_t i = 0; i < state.processIds.size(); ++i)
            details += QString("P%1").arg(state.processIds[i]).leftJustified(10) + joined(state.allocation[i]) + " | " + joined(state.request[i]) + "\n";
    }
    detail_->setPlainText(details);
}

void IncidentSimulatorPanel::refreshWorkers() {
    const auto& workers = workers_.workers();
    workerTable_->setRowCount(static_cast<int>(workers.size()));
    for (std::size_t i = 0; i < workers.size(); ++i) {
        const auto& worker = workers[i];
        QString state;
        if (!worker.reaped) state = mode_ == Mode::Paused ? "Paused" : "Running";
        else if (worker.lost) state = "Ended unexpectedly, reaped";
        else if (WIFSIGNALED(worker.waitStatus)) state = QString("Killed by signal %1, reaped").arg(WTERMSIG(worker.waitStatus));
        else state = "Ended, reaped";
        setRow(workerTable_, static_cast<int>(i), {text(worker.role), processId(worker.pid), processId(workers_.groupId()), state});
    }
    if (workers_.aliveCount() > 0)
        groupLabel_->setText(QString("Process group %1: %2 of %3 workers %4.")
                                 .arg(processId(workers_.groupId()))
                                 .arg(workers_.aliveCount())
                                 .arg(static_cast<int>(workers.size()))
                                 .arg(QString(mode_ == Mode::Paused ? "paused" : "running")));
    else
        groupLabel_->setText(hasCleanup_ ? groupSummary() : QString("No worker group is running."));
}

QJsonObject IncidentSimulatorPanel::reportJson() const {
    QJsonArray events;
    for (std::size_t i = 0; i < timeline_.size(); ++i) {
        const auto& item = timeline_[i];
        QJsonObject event;
        event["sequence"] = static_cast<int>(i) + 1;
        event["timestamp_utc"] = item.time;
        event["module"] = text(item.event.module);
        event["event"] = text(item.event.event);
        event["detail"] = text(item.event.detail);
        event["deadlocked_processes"] = idArray(item.event.deadlockedProcessIds);
        event["graph"] = graph::toJson(item.event.graph);
        if (!item.event.state.processIds.empty()) event["banker_state"] = banker::stateToJson(item.event.state);
        events.append(event);
    }
    QJsonObject group;
    group["process_group_id"] = static_cast<qint64>(workers_.groupId());
    group["workers_at_cancellation"] = cleanup_.workers;
    group["workers_reaped"] = cleanup_.reaped;
    group["group_empty"] = cleanup_.groupEmpty;
    group["sigkill_needed"] = cleanup_.escalated;
    group["cancellation_ms"] = cleanup_.cancellationMs;
    group["cleanup_ms"] = cleanup_.cleanupMs;
    QJsonObject report;
    report["incident_id"] = incidentId_;
    report["source"] = sourceName_;
    report["strategy"] = strategyName_;
    report["stopped_early"] = mode_ == Mode::Stopped;
    report["deadlock_found"] = simulation_.deadlockFound();
    report["deadlock_resolved"] = simulation_.deadlockFound() && simulation_.resolved();
    report["terminated_processes"] = idArray(simulation_.terminatedIds());
    report["worker_group"] = group;
    report["events"] = events;
    return report;
}

QString IncidentSimulatorPanel::reportMarkdown() const {
    QStringList victims;
    for (const int id : simulation_.terminatedIds()) victims << "P" + QString::number(id);
    QString result = simulation_.resolved() ? "No deadlock found" : "Deadlock detection had not run yet";
    if (simulation_.deadlockFound()) result = simulation_.resolved() ? "Deadlock found and resolved" : "Deadlock found, not resolved";
    if (mode_ == Mode::Stopped) result += " (the simulation was stopped early)";
    QString report = "# Incident report\n\n";
    report += "- Incident: " + incidentId_ + "\n- Graph: " + sourceName_ + "\n- Victim strategy: " + strategyName_ + "\n";
    report += "- Result: " + result + "\n- Terminated processes: " + (victims.isEmpty() ? QString("none") : victims.join(", ")) + "\n";
    report += "- Worker group: " + groupSummary() + "\n\n## Timeline\n\n| # | Time (UTC) | Module | Event | What happened |\n|---|---|---|---|---|\n";
    for (std::size_t i = 0; i < timeline_.size(); ++i) {
        const auto& item = timeline_[i];
        QString detail = text(item.event.detail);
        detail.replace("|", "\\|");
        report += "| " + QString::number(static_cast<int>(i) + 1) + " | " + item.time + " | " + text(item.event.module) + " | " + text(item.event.event) + " | " + detail + " |\n";
    }
    return report;
}

void IncidentSimulatorPanel::exportReport() {
    if (timeline_.empty()) return;
    const QString path = QFileDialog::getSaveFileName(this, "Export incident report", QDir::homePath() + "/" + incidentId_ + ".md",
                                                      "Report (*.md);;Full data (*.json)");
    if (path.isEmpty()) return;
    const QByteArray data = path.endsWith(".json", Qt::CaseInsensitive) ? QJsonDocument(reportJson()).toJson(QJsonDocument::Indented) : reportMarkdown().toUtf8();
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) || file.write(data) != data.size()) {
        QMessageBox::warning(this, "Export failed", file.errorString());
        return;
    }
    emit activity("Incident report exported to " + path);
}

void IncidentSimulatorPanel::runExperiment() {
    if (experimentThread_) return;
    experimentStop_ = false;
    experimentButton_->setEnabled(false);
    experimentStatus_->setText("Running: starting, cancelling and reaping worker groups...");
    const std::string executable = QFile::encodeName(workerExecutable()).toStdString();
    experimentThread_ = QThread::create([this, executable] {
        std::string error;
        const auto rows = runWorkerGroupExperiment(executable, standardGroupSizes(), 5, error, &experimentStop_);
        QMetaObject::invokeMethod(this, [this, rows, error] {
            experimentButton_->setEnabled(true);
            experimentTable_->setRowCount(static_cast<int>(rows.size()));
            QVector<QPointF> cancellation, cleanup;
            for (std::size_t i = 0; i < rows.size(); ++i) {
                const auto& row = rows[i];
                setRow(experimentTable_, static_cast<int>(i), {QString::number(row.workers), number(row.cancellationMs), number(row.cleanupMs), QString(row.allReaped ? "Yes" : "No")});
                cancellation.append(QPointF(row.workers, row.cancellationMs));
                cleanup.append(QPointF(row.workers, row.cleanupMs));
            }
            if (!rows.empty())
                ui::showExperiment(experimentChart_, "Number of workers against time", "Workers in the incident", "Time (ms)",
                                   {ui::ChartSeries{"Cancellation time", cancellation}, ui::ChartSeries{"Cleanup time", cleanup}});
            if (!error.empty()) {
                experimentStatus_->setText("Experiment failed: " + text(error));
                return;
            }
            const QString folder = QDir::homePath() + "/deadlock_studio_results";
            const QString path = folder + "/worker_group_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".csv";
            const QByteArray csv = QByteArray::fromStdString(groupExperimentCsv(rows));
            QFile file(path);
            const bool saved = QDir().mkpath(folder) && file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(csv) == csv.size();
            experimentStatus_->setText("Average of 5 runs per size, measured on this machine. " + (saved ? "Saved to " + path : QString("The CSV could not be saved.")));
            emit activity("Worker group experiment finished.");
        }, Qt::QueuedConnection);
    });
    connect(experimentThread_, &QThread::finished, this, [this] {
        experimentThread_->deleteLater();
        experimentThread_ = nullptr;
    });
    experimentThread_->start();
}
}

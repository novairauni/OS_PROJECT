#include "performance_panel.h"
#include "graph_model.h"
#include "deadlock_detector.h"
#include "graph_validator.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QHeaderView>
#include <QDateTime>
#include <QStringList>
#include <QPainter>
#include <algorithm>
#ifdef DEADLOCK_STUDIO_HAS_QT_CHARTS
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QLegend>
#include <QtCharts/QValueAxis>
#include <QColor>
// Dark chart theme so charts match the dark application stylesheet (F14).
static QChart* darkChart(QChart*c){c->setTheme(QChart::ChartThemeDark);c->setBackgroundBrush(QColor("#111e31"));c->setBackgroundRoundness(8);c->setTitleBrush(QColor("#e5edf8"));return c;}
#endif

namespace ds::graph {
namespace {
GraphModel workload(int processCount, int resourceCount, bool multipleInstances) {
    GraphModel model;
    model.scenarioName = multipleInstances ? "Synthetic multiple-instance workload" : "Synthetic single-instance workload";
    for (int i = 0; i < processCount; ++i)
        GraphModelOps::addProcess(model, "P" + std::to_string(i + 1));
    const int instances = multipleInstances ? std::max(2, processCount / resourceCount + 1) : 1;
    for (int j = 0; j < resourceCount; ++j)
        GraphModelOps::addResource(model, "R" + std::to_string(j + 1), instances);

    std::string error;
    for (int i = 0; i < processCount; ++i) {
        const int requestedResource = ((i + 1) % resourceCount) + 1;
        if (i < resourceCount) {
            if (!GraphModelOps::addEdge(model, {i + 1, i + 1, EdgeKind::Allocation, 1}, error))
                return GraphModel{};
        }
        if (!GraphModelOps::addEdge(model, {i + 1, requestedResource, EdgeKind::Request, 1}, error))
            return GraphModel{};
    }
    return model;
}
}

PerformancePanel::PerformancePanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(28, 24, 28, 24);
    auto* title = new QLabel("Graph Performance Center");
    title->setObjectName("pageTitle");
    layout->addWidget(title);
    auto* description = new QLabel("Reproducible synthetic workloads. DFS and multiple-instance matrix detection are measured separately because they use different resource-instance assumptions.");
    description->setWordWrap(true);
    description->setObjectName("muted");
    layout->addWidget(description);

    auto* toolbar = new QHBoxLayout;
    summary_ = new QLabel("No benchmark run in this session.");
    summary_->setObjectName("muted");
    toolbar->addWidget(summary_);
    toolbar->addStretch();
    auto* run = new QPushButton("Run six workloads");
    run->setObjectName("primaryButton");
    toolbar->addWidget(run);
    layout->addLayout(toolbar);

    table_ = new QTableWidget(0, 9);
    table_->setHorizontalHeaderLabels({"Processes", "Resources", "Mode", "Time (ms)", "Visited nodes", "Processed edges", "Cycles", "Deadlocked processes", "Estimated memory (B)"});
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->hide();
    table_->setAlternatingRowColors(true);
    layout->addWidget(table_, 1);

#ifdef DEADLOCK_STUDIO_HAS_QT_CHARTS
    auto* dfsSeries = new QLineSeries;
    dfsSeries->setName("DFS • single-instance RAG");
    auto* matrixSeries = new QLineSeries;
    matrixSeries->setName("Matrix • multiple instances");
    auto* chart = darkChart(new QChart);
    chart->addSeries(dfsSeries);
    chart->addSeries(matrixSeries);
    chart->setTitle("Measured detection time by process count");
    chart->legend()->setVisible(true);
    auto* xAxis = new QValueAxis;
    xAxis->setTitleText("Processes");
    auto* yAxis = new QValueAxis;
    yAxis->setTitleText("Execution time (ms)");
    chart->addAxis(xAxis, Qt::AlignBottom);
    chart->addAxis(yAxis, Qt::AlignLeft);
    dfsSeries->attachAxis(xAxis);
    dfsSeries->attachAxis(yAxis);
    matrixSeries->attachAxis(xAxis);
    matrixSeries->attachAxis(yAxis);
    auto* chartView = new QChartView(chart);
    chartView->setRenderHint(QPainter::Antialiasing);
    chartView->setMinimumHeight(320);
    layout->addWidget(chartView);

    connect(run, &QPushButton::clicked, this, [this, dfsSeries, matrixSeries, xAxis, yAxis] {
        dfsSeries->clear();
        matrixSeries->clear();
        runExperiments();
        double maxY = 0.0;
        for (int row = 0; row < table_->rowCount(); ++row) {
            const double x = table_->item(row, 0)->text().toDouble();
            const double y = table_->item(row, 3)->text().toDouble();
            if (table_->item(row, 2)->text().startsWith("DFS"))
                dfsSeries->append(x, y);
            else
                matrixSeries->append(x, y);
            maxY = std::max(maxY, y);
        }
        xAxis->setRange(0, 220);
        yAxis->setRange(0, std::max(0.01, maxY * 1.15));
    });
#else
    connect(run, &QPushButton::clicked, this, &PerformancePanel::runExperiments);
#endif
}

void PerformancePanel::runExperiments() {
    const int sizes[][2] = {{5, 3}, {10, 5}, {25, 10}, {50, 20}, {100, 30}, {200, 50}};
    table_->setRowCount(0);
    for (const auto& size : sizes) {
        for (const bool multipleInstances : {false, true}) {
            auto model = workload(size[0], size[1], multipleInstances);
            const auto validation = GraphValidator::validate(model);
            if (!validation.valid)
                continue;

            DetectionMetrics metrics;
            int cycles = 0;
            int deadlockedProcesses = 0;
            QString mode;
            if (multipleInstances) {
                const auto result = DeadlockDetector::detectMultipleInstances(model);
                metrics = result.metrics;
                deadlockedProcesses = static_cast<int>(result.deadlockedProcessIds.size());
                mode = "Matrix / multi-instance";
            } else {
                const auto result = DeadlockDetector::detectSingleInstanceCycles(model);
                metrics = result.metrics;
                cycles = static_cast<int>(result.metrics.detectedCycles);
                deadlockedProcesses = static_cast<int>(result.processIds.size());
                mode = "DFS / single-instance";
            }

            const int row = table_->rowCount();
            table_->insertRow(row);
            const QStringList values = {
                QString::number(size[0]), QString::number(size[1]), mode,
                QString::number(metrics.elapsedMilliseconds, 'f', 5),
                QString::number(metrics.visitedNodes), QString::number(metrics.processedEdges),
                QString::number(cycles), QString::number(deadlockedProcesses),
                QString::number(metrics.estimatedMemoryBytes)
            };
            for (int column = 0; column < values.size(); ++column)
                table_->setItem(row, column, new QTableWidgetItem(values[column]));
        }
    }
    summary_->setText("Completed at " + QDateTime::currentDateTime().toString("HH:mm:ss") +
                      " • 6 sizes × 2 models • measured on this machine; synthetic workload.");
}
}

#pragma once
// Line chart used by the experiment tabs (Recovery and Incident Simulator), in the application's dark theme.
#include <QColor>
#include <QPainter>
#include <QPointF>
#include <QString>
#include <QVector>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLegend>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>
#include <algorithm>

namespace ds::ui {
struct ChartSeries {
    QString name;
    QVector<QPointF> points;
};

inline QChartView* experimentChartView() {
    auto* view = new QChartView;
    view->setRenderHint(QPainter::Antialiasing);
    view->setMinimumHeight(260);
    return view;
}

inline void showExperiment(QChartView* view, const QString& title, const QString& xTitle, const QString& yTitle,
                           const QVector<ChartSeries>& series) {
    auto* chart = new QChart;
    chart->setTheme(QChart::ChartThemeDark);
    chart->setBackgroundBrush(QColor("#111e31"));
    chart->setBackgroundRoundness(8);
    chart->setTitle(title);
    chart->setTitleBrush(QColor("#e5edf8"));
    auto* x = new QValueAxis;
    auto* y = new QValueAxis;
    x->setTitleText(xTitle);
    y->setTitleText(yTitle);
    x->setLabelFormat("%.0f");
    chart->addAxis(x, Qt::AlignBottom);
    chart->addAxis(y, Qt::AlignLeft);
    double maxX = 1, maxY = 0;
    for (const auto& item : series) {
        auto* line = new QLineSeries;
        line->setName(item.name);
        line->setPointsVisible(true);
        for (const auto& point : item.points) {
            line->append(point);
            maxX = std::max(maxX, point.x());
            maxY = std::max(maxY, point.y());
        }
        chart->addSeries(line);
        line->attachAxis(x);
        line->attachAxis(y);
    }
    x->setRange(0, maxX * 1.05);
    y->setRange(0, std::max(0.001, maxY * 1.15));
    chart->legend()->setVisible(series.size() > 1);
    QChart* previous = view->chart();
    view->setChart(chart);
    delete previous;  // QChartView does not delete the chart it replaces
}
}  // namespace ds::ui

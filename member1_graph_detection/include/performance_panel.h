#pragma once
#include <QWidget>
class QTableWidget;
class QLabel;
namespace ds::graph {
class PerformancePanel : public QWidget {
    Q_OBJECT
public:
    explicit PerformancePanel(QWidget*parent=nullptr);
private slots:void runExperiments();
private:QTableWidget*table_{};QLabel*summary_{};
};
}

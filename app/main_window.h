#pragma once
#include <QMainWindow>
class QListWidget;class QStackedWidget;class QLabel;class QPlainTextEdit;
namespace ds::graph {class GraphPanel;class PerformancePanel;class SignalBridge;}
namespace ds::banker {class BankerPanel;}
namespace ds::recovery {class RecoveryPanel;}
namespace ds::incident {class IncidentSimulatorPanel;}
class MainWindow : public QMainWindow {
    Q_OBJECT
public:explicit MainWindow(QWidget*parent=nullptr);~MainWindow()override;
protected:void closeEvent(QCloseEvent*event)override;
private slots:void navigate(int row);void appendActivity(const QString&message);void updateSummary(int processes,int resources,int edges,const QString&status);void exportSignalSnapshot();
private:QWidget*makeDashboard();QWidget*makePlaceholder(const QString&title,const QString&description);QWidget*makeLogs();void applyTheme();
    QListWidget*navigation_{};QStackedWidget*pages_{};QLabel*processValue_{};QLabel*resourceValue_{};QLabel*availableValue_{};QLabel*requestValue_{};QLabel*statusValue_{};QLabel*safetyValue_{};QLabel*recoveryValue_{};QLabel*recoveryCountValue_{};QLabel*moduleValue_{};QPlainTextEdit*logs_{};ds::graph::GraphPanel*graphPanel_{};ds::banker::BankerPanel*bankerPanel_{};ds::recovery::RecoveryPanel*recoveryPanel_{};ds::incident::IncidentSimulatorPanel*simulatorPanel_{};ds::graph::SignalBridge*signalBridge_{};
};

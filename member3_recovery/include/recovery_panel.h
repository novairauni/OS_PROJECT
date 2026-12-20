#pragma once
#include <QWidget>
#include <QJsonObject>
#include <QJsonArray>
#include <atomic>
#include <vector>
#include "recovery_model.h"
class QLabel;class QTableWidget;class QComboBox;class QPlainTextEdit;class QPushButton;class QThread;class QDoubleSpinBox;class QSlider;class QChartView;
namespace ds::recovery {
class RecoveryPanel:public QWidget {
 Q_OBJECT
public:
 explicit RecoveryPanel(QWidget*parent=nullptr);~RecoveryPanel() override;
 void setSnapshot(const ResourceSnapshot& snapshot);
 const ResourceSnapshot& snapshot()const{return input_.state;}
signals:void activity(const QString&);void recoveryCommitted(const QString& status,int recoveryCount);
private slots:void loadDemo();void refreshInput();void compareStrategies();void executeSelected();void exportHistory();void loadHistory();void startHistoryReplay();void stepHistoryReplay();void returnToLive();void renderHistoryEvent(int index);void runSelectionExperiment();
private:
 void startFifoListener();void stopFifoListener();void acceptGraphEvent(const QJsonObject&);void acceptBankerEvent(const QJsonObject&);void applyBankerMetadata(const QJsonObject&);void acceptRecoveryEvent(const QJsonObject&);void publishGraphRefresh(const ResourceSnapshot&,const QJsonObject&);void rebuildTables();void appendHistory(const QString&,const QJsonObject&);bool collectProfiles(QString&);QJsonObject workerRequest(const QString&,const std::vector<int>& victims={},const QString& strategy=QString(),const QString& action=QString())const;void setBusy(bool);
 Input input_;QTableWidget*processTable_{};QTableWidget*resourceTable_{};QTableWidget*scoreTable_{};QTableWidget*historyTable_{};QSlider*historySlider_{};QLabel*historyMode_{};QLabel*analyticsLabel_{};QComboBox*strategyBox_{};QComboBox*actionBox_{};QComboBox*restartBox_{};QLabel*status_{};QLabel*incidentLabel_{};QPlainTextEdit*details_{};QPushButton*compareButton_{};QPushButton*executeButton_{};QPushButton*cancelButton_{};std::atomic<bool>cancelRequested_{false};QThread*workerThread_{};QThread*experimentThread_{};QPushButton*experimentButton_{};QLabel*experimentStatus_{};QTableWidget*experimentTable_{};QChartView*experimentChart_{};QDoubleSpinBox*weightPriority_{};QDoubleSpinBox*weightWork_{};QDoubleSpinBox*weightAllocation_{};QDoubleSpinBox*weightRestart_{};QDoubleSpinBox*weightImportance_{};QThread*fifoThread_{};std::atomic<bool>fifoStop_{false};int graphFd_{-1},bankerFd_{-1},recoveryFd_{-1},graphRefreshFd_{-1};bool ownsGraphFifo_{false},ownsBankerFifo_{false},ownsRecoveryFifo_{false},ownsGraphRefreshFifo_{false};QJsonObject graphSnapshot_;QJsonObject bankerMetadata_;QJsonObject pendingRecoveryReport_;QJsonObject pendingAck_;ResourceSnapshot pendingUpdatedState_;QString pendingRecoveryId_;bool pendingCommit_{false};Selection selection_;std::vector<int>recommendedVictims_;int recoveryCount_{};int replayIndex_{-1};bool replaying_{false};bool demoMode_{false};qint64 latestSnapshotGraphVersion_{-1};QString liveDetails_;QJsonArray history_;
};
}

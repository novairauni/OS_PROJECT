#include "main_window.h"
#include "graph_panel.h"
#include "performance_panel.h"
#include "signal_bridge.h"
#include "graph_json.h"
#include "banker_panel.h"
#include "recovery_panel.h"
#include "incident_simulator_panel.h"
#include <QCloseEvent>
#include <QDateTime>
#include <QFile>
#include <QFrame>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QDir>
#include <QMessageBox>
#include <numeric>
#include <QTimer>
#include <QScrollArea>
#include <QPalette>
#include <QColor>

// Wrap a page so it scrolls instead of being squeezed/clipped at small window sizes (F15, F18).
static QWidget* scrollPage(QWidget*page){auto*area=new QScrollArea;area->setObjectName("pageScroll");area->setWidgetResizable(true);area->setFrameShape(QFrame::NoFrame);area->viewport()->setObjectName("pageViewport");QPalette dark=area->viewport()->palette();dark.setColor(QPalette::Window,QColor("#0b1220"));area->viewport()->setPalette(dark);area->viewport()->setAutoFillBackground(true);area->setWidget(page);page->setAutoFillBackground(false);/* QScrollArea::setWidget turns auto-fill on, which painted a light page */return area;}
MainWindow::MainWindow(QWidget*p):QMainWindow(p){setWindowTitle("Deadlock Studio | Operating Systems Lab");resize(1500,940);setMinimumSize(1120,720);applyTheme();auto*central=new QWidget;auto*root=new QHBoxLayout(central);root->setContentsMargins(0,0,0,0);root->setSpacing(0);auto*sidebar=new QFrame;sidebar->setObjectName("sidebar");sidebar->setFixedWidth(256);auto*sl=new QVBoxLayout(sidebar);sl->setContentsMargins(18,24,18,18);sl->setSpacing(12);auto*brand=new QLabel("◈  DEADLOCK STUDIO");brand->setObjectName("brand");sl->addWidget(brand);auto*tag=new QLabel("OS RESOURCE LAB  /  G4");tag->setObjectName("sidebarTag");sl->addWidget(tag);sl->addSpacing(24);navigation_=new QListWidget;navigation_->setObjectName("navigation");const QStringList items={"Overview","Graph Editor & Detection","Banker's Avoidance","Recovery Manager","Incident Simulator","Performance Center","xv6 Kernel Lab","System Activity","Settings & About"};for(const auto&i:items)navigation_->addItem(i);navigation_->setCurrentRow(0);sl->addWidget(navigation_,1);auto*foot=new QLabel("TEAM BUILD  •  v1.2\nC++17  /  Qt 6  /  Ubuntu");foot->setObjectName("sidebarFoot");sl->addWidget(foot);root->addWidget(sidebar);pages_=new QStackedWidget;pages_->setObjectName("pageHost");pages_->addWidget(scrollPage(makeDashboard()));graphPanel_=new ds::graph::GraphPanel;pages_->addWidget(scrollPage(graphPanel_));bankerPanel_=new ds::banker::BankerPanel;pages_->addWidget(scrollPage(bankerPanel_));recoveryPanel_=new ds::recovery::RecoveryPanel;pages_->addWidget(scrollPage(recoveryPanel_));simulatorPanel_=new ds::incident::IncidentSimulatorPanel([this]{return graphPanel_->model();});pages_->addWidget(scrollPage(simulatorPanel_));pages_->addWidget(scrollPage(new ds::graph::PerformancePanel));pages_->addWidget(makePlaceholder("xv6 Kernel Lab","Member 1: dlwatch(int enable). Member 2: setprocclaim(int max_children). Member 3: recoverproc(int pid) is implemented in the provided xv6 patch. Build and test xv6-riscv/QEMU separately; the desktop app does not depend on the kernel build."));pages_->addWidget(makeLogs());pages_->addWidget(makePlaceholder("Settings & About","Deadlock Studio • CS-325L Operating Systems Lab • Air University Islamabad • Group G4."));root->addWidget(pages_,1);setCentralWidget(central);connect(navigation_,&QListWidget::currentRowChanged,this,&MainWindow::navigate);connect(graphPanel_,&ds::graph::GraphPanel::activity,this,&MainWindow::appendActivity);connect(bankerPanel_,&ds::banker::BankerPanel::activity,this,&MainWindow::appendActivity);connect(recoveryPanel_,&ds::recovery::RecoveryPanel::activity,this,&MainWindow::appendActivity);connect(simulatorPanel_,&ds::incident::IncidentSimulatorPanel::activity,this,&MainWindow::appendActivity);connect(bankerPanel_,&ds::banker::BankerPanel::stateChanged,this,[this](int,int,int,const QString&){recoveryPanel_->setSnapshot(bankerPanel_->state());});connect(recoveryPanel_,&ds::recovery::RecoveryPanel::recoveryCommitted,this,[this](const QString&status,int count){if(recoveryValue_)recoveryValue_->setText(status);if(recoveryCountValue_)recoveryCountValue_->setText(QString::number(count));if(moduleValue_)moduleValue_->setText("Graph online • Banker online • Recovery online");});recoveryPanel_->setSnapshot(bankerPanel_->state());connect(bankerPanel_,&ds::banker::BankerPanel::stateChanged,this,[this](int p,int r,int a,const QString&status){if(processValue_)processValue_->setText(QString::number(p));if(resourceValue_)resourceValue_->setText(QString::number(r));if(availableValue_)availableValue_->setText(QString::number(a));int active=0;for(const auto&row:bankerPanel_->state().request)for(int value:row)active+=value;if(requestValue_)requestValue_->setText(QString::number(active));if(safetyValue_)safetyValue_->setText(status);if(moduleValue_)moduleValue_->setText("Graph online • Banker online • Recovery online");});connect(graphPanel_,&ds::graph::GraphPanel::graphSummaryChanged,this,&MainWindow::updateSummary);QString error;if(!ds::graph::SignalBridge::install(error))appendActivity("Signal setup warning: "+error);signalBridge_=new ds::graph::SignalBridge(this);signalBridge_->setSnapshotCallback([this]{exportSignalSnapshot();});signalBridge_->setShutdownCallback([this]{close();});// Run after the panels' own zero-delay setup (FIFO readers), so startup snapshots and log lines are not lost.
    QTimer::singleShot(0,this,[this]{graphPanel_->initialize();updateSummary(int(graphPanel_->model().processes.size()),int(graphPanel_->model().resources.size()),int(graphPanel_->model().edges.size()),"Ready");appendActivity("Application started. Graph, Banker and Recovery modules ready.");});}
MainWindow::~MainWindow(){if(graphPanel_)graphPanel_->stop();}
void MainWindow::applyTheme(){setStyleSheet(R"(
QMainWindow,QWidget#pageHost,QWidget#pageViewport{background:#0b1220;color:#e5edf8;font-family:'Inter','Segoe UI','DejaVu Sans',sans-serif;font-size:13px;}
QScrollArea#pageScroll{background:#0b1220;border:0;} QDialog,QMessageBox,QInputDialog{background:#111e31;color:#e5edf8;} QMessageBox QLabel,QDialog QLabel{color:#e5edf8;} QChartView{background:#0f1a2b;border:0;}
QLabel,QCheckBox,QRadioButton{color:#dce8f7;} QGroupBox{color:#dce8f7;border:1px solid #243750;border-radius:10px;margin-top:14px;padding-top:8px;} QGroupBox::title{subcontrol-origin:margin;left:12px;padding:0 6px;color:#a9bfd7;font-weight:700;}
QTabWidget::pane{border:1px solid #243750;border-radius:8px;background:#0f1a2b;} QTabBar::tab{background:#152438;color:#a9bfd7;padding:7px 14px;border:1px solid #243750;border-bottom:0;border-top-left-radius:6px;border-top-right-radius:6px;} QTabBar::tab:selected{background:#1d3554;color:#f8fafc;}
QTabBar::tab:hover:!selected{background:#1a2d47;color:#dce8f7;} QTabBar::scroller{width:44px;} QTabBar QToolButton{background:#1b2b42;border:1px solid #314863;color:#dce8f7;}
QFrame#stepGuide{background:#101d30;border:1px solid #243750;border-radius:10px;} QLabel#stepNumber{background:#1d3554;color:#93c5fd;border-radius:12px;font-weight:800;} QLabel#stepText{color:#c4d2e3;} QLabel#cardTitle{font-size:14px;font-weight:700;color:#eaf3ff;} QLabel#fieldLabel{color:#a9bfd7;font-weight:600;}
QPlainTextEdit#evidence{font-family:'DejaVu Sans Mono','Consolas',monospace;font-size:12px;} QTableWidget::item{padding:4px 8px;} QTableWidget::indicator,QCheckBox::indicator{width:14px;height:14px;border:1px solid #6f8fb5;border-radius:3px;background:#0b1728;} QTableWidget::indicator:checked,QCheckBox::indicator:checked{background:#3b82f6;border-color:#93c5fd;} QAbstractScrollArea::corner{background:#0b1728;border:0;}
QTableWidget::item:selected,QTreeWidget::item:selected,QListView::item:selected{background:#244a76;color:#ffffff;} QTableCornerButton::section{background:#172940;border:0;}
QSlider::groove:horizontal{background:#23364e;height:4px;border-radius:2px;} QSlider::handle:horizontal{background:#60a5fa;width:14px;margin:-6px 0;border-radius:7px;}
QScrollBar:vertical{background:#0b1220;width:10px;} QScrollBar::handle:vertical{background:#2a3e59;border-radius:5px;min-height:30px;} QScrollBar:horizontal{background:#0b1220;height:10px;} QScrollBar::handle:horizontal{background:#2a3e59;border-radius:5px;min-width:30px;} QScrollBar::add-line,QScrollBar::sub-line{width:0;height:0;}
QFrame#sidebar{background:#101b2d;border-right:1px solid #23334b;} QLabel#brand{font-size:15px;font-weight:800;color:#f8fafc;letter-spacing:0.5px;} QLabel#sidebarTag,QLabel#sidebarFoot{color:#7f93ad;font-size:10px;letter-spacing:1px;} QListWidget#navigation{background:transparent;border:0;color:#9fb1c9;outline:0;} QListWidget#navigation::item{padding:13px 12px;border-radius:8px;margin:3px 0;} QListWidget#navigation::item:selected{background:#1d3554;color:#eaf3ff;border-left:3px solid #60a5fa;} QListWidget#navigation::item:hover{background:#182a42;color:#fff;}
QLabel#pageTitle{font-size:26px;font-weight:750;color:#f8fafc;} QLabel#muted{color:#91a4bd;} QLabel#sectionTitle{font-size:11px;font-weight:800;color:#8ea5c1;letter-spacing:1.2px;} QFrame#surfacePanel{background:#111e31;border:1px solid #243750;border-radius:12px;} QLabel#statusPill{background:#153b35;color:#5eead4;border:1px solid #21685e;border-radius:12px;padding:7px 12px;font-weight:700;} QLabel#statusPill[tone="info"]{background:#162f52;color:#93c5fd;border-color:#2c5590;} QLabel#statusPill[tone="warn"]{background:#3b2f12;color:#fcd34d;border-color:#7a5f1c;} QLabel#statusPill[tone="danger"]{background:#43202c;color:#fda4af;border-color:#8b3a4c;} QLabel#modeValue{font-size:18px;font-weight:700;color:#93c5fd;}
QPushButton{background:#1b2b42;color:#dce8f7;border:1px solid #314863;border-radius:7px;padding:8px 12px;font-weight:600;} QPushButton:hover{background:#263c59;border-color:#52749c;} QPushButton:disabled{color:#60738b;background:#172337;} QPushButton#primaryButton{background:#2563eb;border:1px solid #3b82f6;color:white;padding:9px 16px;} QPushButton#primaryButton:hover{background:#1d4ed8;}
QTreeWidget,QPlainTextEdit,QTableWidget,QComboBox,QLineEdit,QSpinBox,QDoubleSpinBox{background:#0b1728;color:#dce8f7;border:1px solid #2a3e59;border-radius:6px;padding:6px;selection-background-color:#244a76;} QTreeWidget::item{padding:6px;} QHeaderView::section{background:#172940;color:#a9bfd7;border:0;padding:6px 8px;font-weight:700;} QTableWidget{gridline-color:#23364e;alternate-background-color:#11213a;} QProgressBar{background:#182a40;border:0;border-radius:2px;} QProgressBar::chunk{background:#3b82f6;border-radius:2px;} QComboBox QAbstractItemView{background:#132239;color:#e5edf8;selection-background-color:#244a76;}
)" );}
QWidget*MainWindow::makeDashboard(){
    auto*w=new QWidget;auto*l=new QVBoxLayout(w);l->setContentsMargins(34,30,34,28);l->setSpacing(18);
    auto*t=new QLabel("Resource management, made visible.");t->setObjectName("pageTitle");l->addWidget(t);
    auto*s=new QLabel("Build a resource-allocation graph, run the correct deadlock detector, and inspect the evidence behind every result.");s->setObjectName("muted");l->addWidget(s);
    auto*cards=new QGridLayout;cards->setSpacing(12);
    auto makeCard=[&](int row,int column,const QString&label,const QString&value,QLabel**out){auto*f=new QFrame;f->setObjectName("surfacePanel");auto*cl=new QVBoxLayout(f);cl->setContentsMargins(16,14,16,14);auto*a=new QLabel(label.toUpper());a->setObjectName("sectionTitle");auto*v=new QLabel(value);v->setWordWrap(true);v->setStyleSheet("font-size:22px;font-weight:800;color:#f8fafc;");if(out)*out=v;cl->addWidget(a);cl->addWidget(v);cards->addWidget(f,row,column);};
    makeCard(0,0,"Processes","0",&processValue_);makeCard(0,1,"Resource types","0",&resourceValue_);makeCard(0,2,"Available instances","0",&availableValue_);
    makeCard(1,0,"Active requests","0",&requestValue_);makeCard(1,1,"Deadlock status","Not run",&statusValue_);makeCard(1,2,"System safety","Pending Member 2",&safetyValue_);
    makeCard(2,0,"Recovery status","Ready for recovery",&recoveryValue_);makeCard(2,1,"Recovery operations","0",&recoveryCountValue_);makeCard(2,2,"Module communication","Graph online",&moduleValue_);
    l->addLayout(cards);
    auto*content=new QHBoxLayout;auto*left=new QFrame;left->setObjectName("surfacePanel");auto*ll=new QVBoxLayout(left);auto*lt=new QLabel("START HERE");lt->setObjectName("sectionTitle");ll->addWidget(lt);auto*guide=new QLabel("1. Load a sample graph or create your own.\n\n2. Validate process/resource IDs, edge directions and resource capacity.\n\n3. Run DFS for single-instance resources or matrix detection for multiple instances.\n\n4. Inspect the reconstructed cycle, affected processes and measured metrics.");guide->setWordWrap(true);guide->setStyleSheet("font-size:14px;color:#c4d2e3;");ll->addWidget(guide);ll->addStretch();
    auto*right=new QFrame;right->setObjectName("surfacePanel");auto*rl=new QVBoxLayout(right);auto*rt=new QLabel("MODULE OWNERSHIP");rt->setObjectName("sectionTitle");rl->addWidget(rt);auto*owners=new QLabel("MEMBER 1   Graph Editor & Detection\nMEMBER 2   Banker's Avoidance\nMEMBER 3   Recovery Manager\n\nAll three core modules are integrated. Recovery commits are version-checked by the authoritative Banker module.");owners->setWordWrap(true);owners->setStyleSheet("font-size:14px;color:#c4d2e3;");rl->addWidget(owners);rl->addStretch();content->addWidget(left,3);content->addWidget(right,2);l->addLayout(content,1);
    auto*hint=new QLabel("SAFE SIMULATION BOUNDARY  •  Recovery and process/resource changes affect simulated entities only, never arbitrary host processes.");hint->setObjectName("muted");l->addWidget(hint);return w;
}
QWidget*MainWindow::makePlaceholder(const QString&t,const QString&d){auto*w=new QWidget;auto*l=new QVBoxLayout(w);l->setContentsMargins(40,40,40,40);auto*title=new QLabel(t);title->setObjectName("pageTitle");auto*desc=new QLabel(d);desc->setObjectName("muted");desc->setWordWrap(true);desc->setMaximumWidth(760);l->addWidget(title);l->addSpacing(12);l->addWidget(desc);l->addStretch();return w;}
QWidget*MainWindow::makeLogs(){auto*w=new QWidget;auto*l=new QVBoxLayout(w);l->setContentsMargins(28,24,28,24);auto*t=new QLabel("System Activity");t->setObjectName("pageTitle");l->addWidget(t);logs_=new QPlainTextEdit;logs_->setReadOnly(true);l->addWidget(logs_);return w;}
void MainWindow::navigate(int row){if(row>=0&&row<pages_->count())pages_->setCurrentIndex(row);}
void MainWindow::appendActivity(const QString&m){if(logs_)logs_->appendPlainText(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")+"  "+m);}
void MainWindow::updateSummary(int p,int r,int,const QString&s){
    int available=0,requests=0;
    if(bankerPanel_){const auto&state=bankerPanel_->state();p=static_cast<int>(state.processIds.size());r=static_cast<int>(state.resourceIds.size());available=std::accumulate(state.available.begin(),state.available.end(),0);for(const auto&row:state.request)for(int value:row)requests+=value;}
    else if(graphPanel_){const auto&model=graphPanel_->model();for(const auto&resource:model.resources)available+=resource.instances;for(const auto&edge:model.edges){if(edge.kind==ds::EdgeKind::Allocation)available-=edge.quantity;else requests+=edge.quantity;}}
    if(processValue_)processValue_->setText(QString::number(p));
    if(resourceValue_)resourceValue_->setText(QString::number(r));
    if(availableValue_)availableValue_->setText(QString::number(available));
    if(requestValue_)requestValue_->setText(QString::number(requests));
    if(statusValue_)statusValue_->setText(s);
    if(safetyValue_&&bankerPanel_&&safetyValue_->text()=="Pending Member 2")safetyValue_->setText("Ready for safety check");
    if(safetyValue_&&!bankerPanel_)safetyValue_->setText("Pending Member 2");
    
    
    if(moduleValue_)moduleValue_->setText(bankerPanel_?"Graph online • Banker online • Recovery online":"Graph online • Banker pending • Recovery pending");
}
void MainWindow::exportSignalSnapshot(){if(!graphPanel_)return;if(graphPanel_->requestWorkerSnapshot())return;/* worker not running: export here instead */const QString path=QDir::tempPath()+"/deadlock_studio_graph_snapshot.json";QString error;if(ds::graph::saveJsonFile(graphPanel_->model(),path,error))appendActivity("SIGUSR1 received: graph snapshot exported to "+path);else appendActivity("SIGUSR1 snapshot failed: "+error);}
void MainWindow::closeEvent(QCloseEvent*e){if(simulatorPanel_)simulatorPanel_->shutdown();if(graphPanel_)graphPanel_->stop();appendActivity("SIGINT/window close: graceful shutdown requested.");e->accept();}

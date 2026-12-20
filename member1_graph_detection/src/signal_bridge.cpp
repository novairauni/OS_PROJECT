#include "signal_bridge.h"
#include <csignal>
#include <cstring>
#include <cerrno>
#include <signal.h>
namespace { volatile sig_atomic_t snapshotRequested=0;volatile sig_atomic_t shutdownRequested=0;void onUsr1(int){snapshotRequested=1;}void onInt(int){shutdownRequested=1;} }
namespace ds::graph {
SignalBridge::SignalBridge(QObject*p):QObject(p){timer_.setInterval(100);connect(&timer_,&QTimer::timeout,this,&SignalBridge::pollSignals);timer_.start();}
bool SignalBridge::install(QString&error){struct sigaction sa{};sigemptyset(&sa.sa_mask);sa.sa_flags=0;sa.sa_handler=SIG_IGN;if(sigaction(SIGPIPE,&sa,nullptr)!=0){error=QString("sigaction SIGPIPE failed: ")+strerror(errno);return false;}sa.sa_handler=onUsr1;if(sigaction(SIGUSR1,&sa,nullptr)!=0){error=QString("sigaction SIGUSR1 failed: ")+strerror(errno);return false;}sa.sa_handler=onInt;if(sigaction(SIGINT,&sa,nullptr)!=0){error=QString("sigaction SIGINT failed: ")+strerror(errno);return false;}return true;}
void SignalBridge::setSnapshotCallback(std::function<void()>c){snapshotCallback_=std::move(c);}void SignalBridge::setShutdownCallback(std::function<void()>c){shutdownCallback_=std::move(c);}
void SignalBridge::pollSignals(){if(snapshotRequested){snapshotRequested=0;if(snapshotCallback_)snapshotCallback_();}if(shutdownRequested){shutdownRequested=0;if(shutdownCallback_)shutdownCallback_();}}
}

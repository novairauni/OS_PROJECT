#include "fifo_manager.h"
#include "message_protocol.h"
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <cerrno>
#include <atomic>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/stat.h>
#include <unistd.h>
namespace ds::graph {
namespace { std::atomic<unsigned long long> messageSequence{0}; const QString sessionIncidentId = QString("graph-session-%1-%2").arg(getpid()).arg(QDateTime::currentMSecsSinceEpoch()); }
FifoManager::FifoManager(){fifos_.push_back({ds::protocol::GraphEventsFifo});fifos_.push_back({ds::protocol::GraphToBankerFifo});fifos_.push_back({ds::protocol::GraphToRecoveryFifo});}
FifoManager::~FifoManager(){shutdown();}
bool FifoManager::prepare(Fifo&f,QString&error){struct stat st{};if(lstat(f.path.c_str(),&st)==0){if(!S_ISFIFO(st.st_mode)){error=QString::fromStdString(f.path)+" exists but is not a FIFO; refusing to replace it.";return false;}if(st.st_uid!=getuid()){error=QString::fromStdString(f.path)+" is owned by another user; refusing to open it.";return false;}}else if(errno==ENOENT){if(mkfifo(f.path.c_str(),0600)!=0){error=QString::fromStdString("mkfifo "+f.path+": "+std::strerror(errno));return false;}f.created=true;}else{error=QString::fromStdString("lstat "+f.path+": "+std::strerror(errno));return false;}return true;}
bool FifoManager::initialize(QString&error){for(auto&f:fifos_)if(!prepare(f,error)){shutdown();return false;}return true;}
int FifoManager::writeLine(Fifo&f,const std::string&line){if(line.size()>static_cast<std::size_t>(ds::protocol::MaxMessageBytes))return -1;int fd=open(f.path.c_str(),O_WRONLY|O_NONBLOCK|O_CLOEXEC);if(fd<0)return 0;const char*p=line.data();std::size_t left=line.size();int waited=0;while(left&&waited<1000){ssize_t n=write(fd,p,left);if(n>0){p+=n;left-=static_cast<std::size_t>(n);}else if(n<0&&errno==EINTR)continue;else if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK)){pollfd pfd{fd,POLLOUT,0};int rc=poll(&pfd,1,100);waited+=100;if(rc<0&&errno!=EINTR)break;}else break;}
    // A partial line would corrupt the reader's next message: terminate the fragment so the reader can discard it.
    if(left&&left<line.size()){const char nl='\n';(void)!write(fd,&nl,1);}close(fd);return left==0?1:-1;}
std::string FifoManager::publish(const std::string&event,const std::string&payload){QJsonObject obj;obj["protocol_version"]=ds::protocol::Version;const auto sequence=++messageSequence;obj["message_id"]=QString::number(QDateTime::currentMSecsSinceEpoch())+"-graph-"+QString::number(sequence);obj["incident_id"]=sessionIncidentId;obj["sequence"]=static_cast<qint64>(sequence);obj["timestamp_utc"]=QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);obj["source"]="graph";obj["target"]=(event=="deadlock.detected"||event=="graph.snapshot")?"recovery,banker":"banker";obj["event"]=QString::fromStdString(event);obj["snapshot_version"]=0;QJsonParseError pe;auto p=QJsonDocument::fromJson(QByteArray::fromStdString(payload),&pe);obj["payload"]=pe.error==QJsonParseError::NoError&&p.isObject()?p.object():QJsonObject{{"raw",QString::fromStdString(payload)}};if(obj.value("payload").toObject().contains("graph"))obj["snapshot_version"]=obj.value("payload").toObject().value("graph").toObject().value("model_version");const auto line=QJsonDocument(obj).toJson(QJsonDocument::Compact).toStdString()+"\n";std::string notDelivered;// fifos_[0] is the optional external event monitor: having no reader there is normal, so only real failures are reported for it.
    auto send=[&](Fifo&f){const int rc=writeLine(f,line);if(rc==0&&&f==&fifos_[0])return;if(rc!=1)notDelivered+=(notDelivered.empty()?"":", ")+f.path+(rc==0?" (no reader)":" (timed out / too large)");};send(fifos_[0]);if(event=="graph.snapshot"||event=="deadlock.detected"){send(fifos_[1]);send(fifos_[2]);}return notDelivered;}
void FifoManager::shutdown(){for(auto&f:fifos_){if(f.fd>=0){close(f.fd);f.fd=-1;}if(f.created){unlink(f.path.c_str());f.created=false;}}}
QString FifoManager::eventsPath()const{return QString::fromStdString(fifos_.front().path);}
}

#include "banker_engine.h"
#include "banker_json.h"
#include "message_protocol.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <algorithm>
#include <atomic>
#include <QJsonArray>
#include <cerrno>
#include <cmath>
#include <cstring>
#include <iostream>
#include <limits.h>
#include <pthread.h>
#include <poll.h>
#include <semaphore.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

namespace {
volatile sig_atomic_t recalculateRequested=0,shutdownRequested=0;
void signalHandler(int sig){if(sig==SIGUSR2)recalculateRequested=1;else if(sig==SIGINT)shutdownRequested=1;}
struct Context {
    ds::banker::State baseline;   // copy taken before either thread starts, so the baseline is never the post-request state
    pthread_mutex_t mutex=PTHREAD_MUTEX_INITIALIZER;
    pthread_cond_t completed=PTHREAD_COND_INITIALIZER;
    sem_t safetyJobs{},requestJobs{};
    ds::banker::State state;
    QJsonObject request,safetyResult,requestResult;
    bool safetyDone=false,requestDone=false,requestMode=false;
    std::string error;
};
bool ownsEventsFifo=false,ownsRecoveryFifo=false;std::atomic<unsigned long long> eventSequence{0};
void prepareFifos(){
  struct Entry{const char*path;bool*owned;};
  Entry entries[]={{"/tmp/ds_banker_events.fifo",&ownsEventsFifo},{"/tmp/ds_banker_to_recovery.fifo",&ownsRecoveryFifo}};
  for(auto&e:entries){struct stat st{};if(lstat(e.path,&st)==0){if(!S_ISFIFO(st.st_mode)||st.st_uid!=getuid())continue;}else if(errno==ENOENT){if(mkfifo(e.path,0600)==0)*e.owned=true;}}
}
bool writeFifo(const char*path,const QJsonObject&obj){
  struct stat st{};if(lstat(path,&st)!=0||!S_ISFIFO(st.st_mode)||st.st_uid!=getuid())return false;
  int fd=open(path,O_WRONLY|O_NONBLOCK|O_CLOEXEC);if(fd<0)return false;
  QByteArray b=QJsonDocument(obj).toJson(QJsonDocument::Compact)+'\n';
  if(b.size()>ds::protocol::MaxMessageBytes){close(fd);return false;}
  const char*data=b.constData();std::size_t remaining=static_cast<std::size_t>(b.size());int waited=0;
  while(remaining>0&&waited<1000){ssize_t n=write(fd,data,remaining);if(n>0){data+=n;remaining-=static_cast<std::size_t>(n);}else if(n<0&&errno==EINTR)continue;else if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK)){pollfd ready{fd,POLLOUT,0};int rc=poll(&ready,1,100);waited+=100;if(rc<0&&errno!=EINTR)break;}else break;}
  close(fd);return remaining==0;
}
bool publishEvent(const char*event,const QJsonObject&payload){
    const auto seq=++eventSequence;QJsonObject o;o["protocol_version"]=1;o["message_id"]=QString::number(getpid())+"-banker-"+QString::number(seq);o["incident_id"]=QString("banker-session-%1").arg(getpid());o["sequence"]=static_cast<qint64>(seq);o["timestamp_utc"]=QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);o["source"]="banker";o["target"]=QString::fromLatin1(event)=="banker.snapshot"?"recovery":"team";o["event"]=event;o["snapshot_version"]=static_cast<qint64>(payload.value("version").toInteger());o["payload"]=payload;
    bool ok=writeFifo("/tmp/ds_banker_events.fifo",o);
    if(QString::fromLatin1(event)=="banker.snapshot")ok=writeFifo("/tmp/ds_banker_to_recovery.fifo",o)&&ok;
    return ok;
}
void cleanupFifos(){if(ownsEventsFifo)unlink("/tmp/ds_banker_events.fifo");if(ownsRecoveryFifo)unlink("/tmp/ds_banker_to_recovery.fifo");}
QJsonObject auditOutstandingRequests(const ds::banker::State&s){
    QJsonArray rows;
    for(std::size_t i=0;i<s.processIds.size();++i){bool withinNeed=true,withinAvailable=true;for(std::size_t j=0;j<s.resourceIds.size();++j){if(s.request[i][j]>s.need[i][j])withinNeed=false;if(s.request[i][j]>s.available[j])withinAvailable=false;}QJsonObject row;row["process_id"]=s.processIds[i];row["within_need"]=withinNeed;row["within_available"]=withinAvailable;row["grantable_by_current_vectors"]=withinNeed&&withinAvailable;rows.append(row);}
    return QJsonObject{{"outstanding_request_audit",rows},{"note","This is a vector-level request audit; a grant still requires the safety algorithm."}};
}
void* safetyThread(void*raw){auto*c=static_cast<Context*>(raw);for(;;){while(sem_wait(&c->safetyJobs)<0&&errno==EINTR){};pthread_mutex_lock(&c->mutex);if(shutdownRequested){pthread_mutex_unlock(&c->mutex);break;}auto local=c->baseline;pthread_mutex_unlock(&c->mutex);auto result=ds::banker::safetyCheck(local);QJsonObject out=ds::banker::safetyToJson(result);pthread_mutex_lock(&c->mutex);c->safetyResult=out;c->safetyDone=true;pthread_cond_broadcast(&c->completed);pthread_mutex_unlock(&c->mutex);}return nullptr;}
void* requestThread(void*raw){auto*c=static_cast<Context*>(raw);for(;;){while(sem_wait(&c->requestJobs)<0&&errno==EINTR){};pthread_mutex_lock(&c->mutex);if(shutdownRequested){pthread_mutex_unlock(&c->mutex);break;}auto local=c->state;auto request=c->request;const bool requestMode=c->requestMode;pthread_mutex_unlock(&c->mutex);QJsonObject out;if(requestMode){int pid=request.value("process_id").toInt(-1);std::vector<int> req;for(const auto&v:request.value("request").toArray())req.push_back(v.toInt(-1));auto result=ds::banker::requestResources(local,pid,req);out["result"]=ds::banker::requestToJson(result);out["state"]=ds::banker::stateToJson(local);}else out=auditOutstandingRequests(local);pthread_mutex_lock(&c->mutex);if(requestMode)c->state=local;c->requestResult=out;c->requestDone=true;pthread_cond_broadcast(&c->completed);pthread_mutex_unlock(&c->mutex);}return nullptr;}
QJsonObject fail(const std::string&s){return QJsonObject{{"ok",false},{"error",QString::fromStdString(s)}};}
}
int main(int argc,char**argv){
    QCoreApplication app(argc,argv);(void)app;
    struct sigaction sa{};sa.sa_handler=signalHandler;sigemptyset(&sa.sa_mask);sigaction(SIGUSR2,&sa,nullptr);sigaction(SIGINT,&sa,nullptr);
    std::string line;if(!std::getline(std::cin,line)){std::cout<<QJsonDocument(fail("No request received on worker stdin.")).toJson(QJsonDocument::Compact).toStdString()<<std::endl;return 2;}
    QJsonParseError pe;auto doc=QJsonDocument::fromJson(QByteArray::fromStdString(line),&pe);if(pe.error!=QJsonParseError::NoError||!doc.isObject()){std::cout<<QJsonDocument(fail("Malformed JSON request.")).toJson(QJsonDocument::Compact).toStdString()<<std::endl;return 2;}
    Context c;auto input=doc.object();if(!ds::banker::stateFromJson(input.value("state").toObject(),c.state,c.error)){std::cout<<QJsonDocument(fail(c.error)).toJson(QJsonDocument::Compact).toStdString()<<std::endl;return 2;}
    const QString op=input.value("operation").toString();if(op!="safety"&&op!="request"){std::cout<<QJsonDocument(fail("Operation must be 'safety' or 'request'.")).toJson(QJsonDocument::Compact).toStdString()<<std::endl;return 2;}
    if(op=="request"){const auto pidValue=input.value("process_id");if(!pidValue.isDouble()||pidValue.toDouble()!=std::floor(pidValue.toDouble())){std::cout<<QJsonDocument(fail("\"process_id\" must be a whole number.")).toJson(QJsonDocument::Compact).toStdString()<<std::endl;return 2;}
        if(!input.value("request").isArray()){std::cout<<QJsonDocument(fail("\"request\" must be an array with one whole number per resource type.")).toJson(QJsonDocument::Compact).toStdString()<<std::endl;return 2;}
        for(const auto&v:input.value("request").toArray()){const double x=v.toDouble(std::nan(""));if(!v.isDouble()||!std::isfinite(x)||x!=std::floor(x)){std::cout<<QJsonDocument(fail("Request values must be whole numbers (got a non-integer value).")).toJson(QJsonDocument::Compact).toStdString()<<std::endl;return 2;}if(x<0){std::cout<<QJsonDocument(fail("Request values cannot be negative.")).toJson(QJsonDocument::Compact).toStdString()<<std::endl;return 2;}}}
    c.request=input;c.requestMode=(op=="request");c.baseline=c.state;prepareFifos();
    if(sem_init(&c.safetyJobs,0,0)!=0){cleanupFifos();std::cout<<QJsonDocument(fail(std::string("sem_init safety: ")+strerror(errno))).toJson(QJsonDocument::Compact).toStdString()<<std::endl;return 3;}
    if(sem_init(&c.requestJobs,0,0)!=0){sem_destroy(&c.safetyJobs);cleanupFifos();std::cout<<QJsonDocument(fail(std::string("sem_init request: ")+strerror(errno))).toJson(QJsonDocument::Compact).toStdString()<<std::endl;return 3;}
    pthread_t safety{},request{};pthread_attr_t attr;int attrInit=pthread_attr_init(&attr);int attrResult=attrInit;
    if(attrInit==0){const size_t stackSize=std::max<size_t>(PTHREAD_STACK_MIN,1024*1024);attrResult=pthread_attr_setstacksize(&attr,stackSize);}
    int a=attrResult==0?pthread_create(&safety,&attr,safetyThread,&c):attrResult;int b=pthread_create(&request,nullptr,requestThread,&c);if(attrInit==0)pthread_attr_destroy(&attr);
    if(a||b){shutdownRequested=1;sem_post(&c.safetyJobs);sem_post(&c.requestJobs);if(!a)pthread_join(safety,nullptr);if(!b)pthread_join(request,nullptr);sem_destroy(&c.safetyJobs);sem_destroy(&c.requestJobs);cleanupFifos();std::cout<<QJsonDocument(fail("Unable to create both pthread workers or set the non-default stack size.")).toJson(QJsonDocument::Compact).toStdString()<<std::endl;return 3;}
    // Both worker roles receive a job for every request. Safety computes the
    // current safe sequence while request processing evaluates the request or
    // audits outstanding vectors; they operate on local snapshots concurrently.
    sem_post(&c.safetyJobs);sem_post(&c.requestJobs);
    pthread_mutex_lock(&c.mutex);while((!c.safetyDone||!c.requestDone)&&!shutdownRequested){struct timespec deadline{};clock_gettime(CLOCK_REALTIME,&deadline);deadline.tv_nsec+=100000000;if(deadline.tv_nsec>=1000000000){deadline.tv_sec++;deadline.tv_nsec-=1000000000;}pthread_cond_timedwait(&c.completed,&c.mutex,&deadline);}QJsonObject safetyResult=c.safetyResult,requestResult=c.requestResult;auto finalState=c.state;pthread_mutex_unlock(&c.mutex);
    QJsonObject response;response["ok"]=true;response["operation"]=op;
    if(c.requestMode){response["result"]=requestResult.value("result");response["state"]=requestResult.value("state");response["baseline_safety"]=safetyResult;}
    else{response["result"]=safetyResult;response["request_audit"]=requestResult;}
    if(recalculateRequested){auto r=ds::banker::safetyCheck(finalState);QJsonObject recalculated=ds::banker::safetyToJson(r);recalculated["version"]=static_cast<qint64>(finalState.version);if(!publishEvent("banker.safety.result",recalculated))response["ipc_warning"]="SIGUSR2 recalculation event had no FIFO reader.";}
    QJsonObject eventResult=response.value("result").toObject();eventResult["version"]=static_cast<qint64>(finalState.version);
    if(!publishEvent(op=="safety"?"banker.safety.result":"banker.request.result",eventResult))response["ipc_warning"]="Banker event FIFO had no active reader; result is still returned through the unnamed pipe.";
    QJsonObject snapshotPayload=ds::banker::stateToJson(finalState);snapshotPayload["source_graph_model_version"]=input.value("source_graph_model_version").toInteger(0);snapshotPayload["priorities"]=input.value("priorities").toArray();snapshotPayload["preemptible_flags"]=input.value("preemptible_flags").toArray();if(!publishEvent("banker.snapshot",snapshotPayload))response["snapshot_ipc_warning"]="Recovery snapshot FIFO had no active reader; state is returned to the GUI and can be republished during integration.";
    shutdownRequested=1;sem_post(&c.safetyJobs);sem_post(&c.requestJobs);pthread_join(safety,nullptr);pthread_join(request,nullptr);sem_destroy(&c.safetyJobs);sem_destroy(&c.requestJobs);cleanupFifos();pthread_cond_destroy(&c.completed);pthread_mutex_destroy(&c.mutex);
    if(shutdownRequested&&response.value("result").isUndefined())response=fail("Worker stopped before completing both jobs.");
    std::cout<<QJsonDocument(response).toJson(QJsonDocument::Compact).toStdString()<<std::endl;return response.value("ok").toBool()?0:1;
}

#include "graph_worker_client.h"
#include "message_protocol.h"
#include <QJsonDocument>
#include <cerrno>
#include <algorithm>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

namespace ds::graph {
namespace {
long long monotonicMs(){timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);return static_cast<long long>(t.tv_sec)*1000+t.tv_nsec/1000000;}
// Reap the worker. After SIGTERM give it up to 1 s, then SIGKILL, so a stuck worker cannot hang the GUI.
pid_t reapWorker(pid_t pid,int&status,bool terminated){if(!terminated){pid_t w;do{w=waitpid(pid,&status,0);}while(w<0&&errno==EINTR);return w;}const long long until=monotonicMs()+1000;while(monotonicMs()<until){pid_t w=waitpid(pid,&status,WNOHANG);if(w==pid||(w<0&&errno!=EINTR))return w;usleep(10000);}kill(pid,SIGKILL);pid_t w;do{w=waitpid(pid,&status,0);}while(w<0&&errno==EINTR);return w;}
bool writeAll(int fd,const char*data,std::size_t size){std::size_t done=0;while(done<size){ssize_t n=::write(fd,data+done,size-done);if(n>0)done+=static_cast<std::size_t>(n);else if(n<0&&errno==EINTR)continue;else return false;}return true;}
}
WorkerReply GraphWorkerClient::run(const QString&path,const QJsonObject&request,int timeoutMs){
    WorkerReply r;const QByteArray line=QJsonDocument(request).toJson(QJsonDocument::Compact)+"\n";if(line.size()>ds::protocol::MaxMessageBytes){r.error="Worker request exceeded 1 MiB limit.";return r;}int toChild[2]{-1,-1},fromChild[2]{-1,-1};
    if(pipe2(toChild,O_CLOEXEC)!=0||pipe2(fromChild,O_CLOEXEC)!=0){r.error=QString("pipe: ")+strerror(errno);if(toChild[0]>=0){close(toChild[0]);close(toChild[1]);}return r;}
    const QByteArray executable=path.toLocal8Bit();pid_t pid=fork();if(pid<0){r.error=QString("fork: ")+strerror(errno);close(toChild[0]);close(toChild[1]);close(fromChild[0]);close(fromChild[1]);return r;}
    if(pid==0){dup2(toChild[0],STDIN_FILENO);dup2(fromChild[1],STDOUT_FILENO);close(toChild[0]);close(toChild[1]);close(fromChild[0]);close(fromChild[1]);char*const args[]={const_cast<char*>(executable.constData()),nullptr};execv(args[0],args);_exit(127);}
    close(toChild[0]);close(fromChild[1]);
    bool terminated=false;if(!writeAll(toChild[1],line.constData(),static_cast<std::size_t>(line.size()))){r.error=QString("pipe write: ")+strerror(errno);kill(pid,SIGTERM);terminated=true;}close(toChild[1]);
    QByteArray output;static thread_local char buffer[65536];bool eof=false;const long long deadline=monotonicMs()+timeoutMs;
    while(!eof&&monotonicMs()<deadline){pollfd pfd{fromChild[0],POLLIN|POLLHUP,0};int wait=static_cast<int>(std::min<long long>(100,deadline-monotonicMs()));if(wait<0)wait=0;int pr=poll(&pfd,1,wait);if(pr<0&&errno==EINTR)continue;if(pr<0){r.error=QString("poll: ")+strerror(errno);break;}if(pr==0)continue;if(pfd.revents&(POLLIN|POLLHUP)){ssize_t n=read(fromChild[0],buffer,sizeof(buffer));if(n>0){output.append(buffer,static_cast<int>(n));if(output.size()>1024*1024){r.error="Worker response exceeded 1 MiB limit.";kill(pid,SIGTERM);terminated=true;break;}}else if(n==0)eof=true;else if(errno!=EINTR){r.error=QString("pipe read: ")+strerror(errno);break;}}}
    close(fromChild[0]);if(!eof){if(r.error.isEmpty())r.error="Graph worker timed out; terminating only the owned worker process.";kill(pid,SIGTERM);terminated=true;}
    int status=0;pid_t waited=reapWorker(pid,status,terminated);if(waited==pid){r.exitCode=WIFEXITED(status)?WEXITSTATUS(status):-1;}else if(r.error.isEmpty())r.error=QString("waitpid: ")+strerror(errno);
    QJsonParseError pe;auto doc=QJsonDocument::fromJson(output.trimmed(),&pe);if(pe.error!=QJsonParseError::NoError||!doc.isObject()){if(r.error.isEmpty())r.error=QString("Worker returned invalid JSON: ")+pe.errorString();return r;}
    r.result=doc.object();r.ok=r.result.value("ok").toBool()&&r.exitCode==0;if(!r.ok&&r.error.isEmpty())r.error=r.result.value("error").toString("Worker reported an error.");return r;
}
}

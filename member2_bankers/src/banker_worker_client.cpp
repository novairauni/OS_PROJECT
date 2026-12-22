#include "banker_worker_client.h"
#include "message_protocol.h"
#include <QJsonDocument>
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
namespace ds::banker { namespace {long long monotonicMs(){timespec t{};clock_gettime(CLOCK_MONOTONIC,&t);return static_cast<long long>(t.tv_sec)*1000+t.tv_nsec/1000000;}
// Reap the worker. After SIGTERM give it up to 1 s, then SIGKILL, so a stuck worker cannot hang the GUI.
pid_t reapWorker(pid_t pid,int&status,bool terminated){if(!terminated){pid_t w;do{w=waitpid(pid,&status,0);}while(w<0&&errno==EINTR);return w;}const long long until=monotonicMs()+1000;while(monotonicMs()<until){pid_t w=waitpid(pid,&status,WNOHANG);if(w==pid||(w<0&&errno!=EINTR))return w;usleep(10000);}kill(pid,SIGKILL);pid_t w;do{w=waitpid(pid,&status,0);}while(w<0&&errno==EINTR);return w;}
bool writeAll(int fd,const char*p,std::size_t n){while(n){ssize_t k=write(fd,p,n);if(k>0){p+=k;n-=static_cast<std::size_t>(k);}else if(k<0&&errno==EINTR)continue;else return false;}return true;}}
WorkerReply BankerWorkerClient::run(const QString&path,const QJsonObject&request,int timeoutMs){WorkerReply r;QByteArray line=QJsonDocument(request).toJson(QJsonDocument::Compact)+'\n';if(line.size()>ds::protocol::MaxMessageBytes){r.error="Worker request exceeds 1 MiB.";return r;}int to[2]{-1,-1},from[2]{-1,-1};if(pipe2(to,O_CLOEXEC)||pipe2(from,O_CLOEXEC)){r.error=QString("pipe: ")+strerror(errno);for(int fd:to)if(fd>=0)close(fd);for(int fd:from)if(fd>=0)close(fd);return r;}QByteArray exe=path.toLocal8Bit();pid_t pid=fork();if(pid<0){r.error=QString("fork: ")+strerror(errno);for(int fd:to)close(fd);for(int fd:from)close(fd);return r;}if(pid==0){dup2(to[0],STDIN_FILENO);dup2(from[1],STDOUT_FILENO);for(int fd:to)close(fd);for(int fd:from)close(fd);char*args[]={exe.data(),nullptr};execv(args[0],args);_exit(127);}close(to[0]);close(from[1]);if(!writeAll(to[1],line.constData(),static_cast<std::size_t>(line.size()))){r.error="Unable to write worker request.";kill(pid,SIGTERM);}close(to[1]);QByteArray output;static thread_local char buf[65536];const long long deadline=monotonicMs()+timeoutMs;bool eof=false;bool terminated=!r.error.isEmpty();while(!eof&&monotonicMs()<deadline){pollfd p{from[0],POLLIN|POLLHUP,0};int wait=static_cast<int>(std::min<long long>(100,deadline-monotonicMs()));if(wait<0)wait=0;int rc=poll(&p,1,wait);if(rc<0&&errno==EINTR)continue;if(rc<0){r.error=QString("poll: ")+strerror(errno);break;}if(rc==0)continue;ssize_t n=read(from[0],buf,sizeof(buf));if(n>0){output.append(buf,int(n));if(output.size()>ds::protocol::MaxMessageBytes){r.error="Worker response exceeds 1 MiB.";kill(pid,SIGTERM);terminated=true;break;}}else if(n==0)eof=true;else if(errno!=EINTR){r.error=QString("read: ")+strerror(errno);break;}}close(from[0]);if(!eof){if(r.error.isEmpty())r.error="Banker worker timed out.";kill(pid,SIGTERM);terminated=true;}int status=0;pid_t w=reapWorker(pid,status,terminated);if(w==pid)r.exitCode=WIFEXITED(status)?WEXITSTATUS(status):-1;else if(r.error.isEmpty())r.error=QString("waitpid: ")+strerror(errno);QJsonParseError pe;auto doc=QJsonDocument::fromJson(output.trimmed(),&pe);if(!doc.isObject()){if(r.error.isEmpty())r.error="Invalid worker JSON response: "+pe.errorString();return r;}r.result=doc.object();r.ok=r.result.value("ok").toBool()&&r.exitCode==0;if(!r.ok&&r.error.isEmpty())r.error=r.result.value("error").toString("Worker failed.");return r;}
}

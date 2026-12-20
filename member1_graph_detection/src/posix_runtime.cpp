#include "posix_runtime.h"
#include "deadlock_detector.h"
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <stdexcept>

namespace ds::graph {
PosixRuntime::PosixRuntime()=default;
PosixRuntime::~PosixRuntime(){stop();}
bool PosixRuntime::start(EventCallback cb,std::string&error){if(started_)return true;callback_=std::move(cb);stopping_=false;
 int rc=pthread_mutex_init(&dataMutex_,nullptr);if(rc){error="pthread_mutex_init: "+std::string(std::strerror(rc));return false;}mutexReady_=true;
 if(sem_init(&detectionJobs_,0,0)!=0){error="sem_init detection: "+std::string(std::strerror(errno));stop();return false;}detectionSemReady_=true;
 if(sem_init(&analyticsJobs_,0,0)!=0){error="sem_init analytics: "+std::string(std::strerror(errno));stop();return false;}analyticsSemReady_=true;
 pthread_attr_t attr;rc=pthread_attr_init(&attr);if(rc){error="pthread_attr_init: "+std::string(std::strerror(rc));stop();return false;}/* Detection uses recursive DFS, so its stack is larger than the 8 MiB default. */const std::size_t stackSize=std::max<std::size_t>(PTHREAD_STACK_MIN,16*1024*1024);rc=pthread_attr_setstacksize(&attr,stackSize);if(rc){error="pthread_attr_setstacksize: "+std::string(std::strerror(rc));pthread_attr_destroy(&attr);stop();return false;}
 rc=pthread_create(&detectionThread_,&attr,&PosixRuntime::detectionEntry,this);if(rc){error="pthread_create detection: "+std::string(std::strerror(rc));pthread_attr_destroy(&attr);stop();return false;}
 rc=pthread_create(&analyticsThread_,nullptr,&PosixRuntime::analyticsEntry,this);pthread_attr_destroy(&attr);if(rc){error="pthread_create analytics: "+std::string(std::strerror(rc));stopping_=true;sem_post(&detectionJobs_);pthread_join(detectionThread_,nullptr);detectionThread_={};stop();return false;}
 started_=true;return true;}
void PosixRuntime::submit(const GraphModel&s){if(!started_||stopping_)return;pthread_mutex_lock(&dataMutex_);protectedGraphSnapshot_=s;detectionQueue_.push_back(protectedGraphSnapshot_);analyticsQueue_.push_back(protectedGraphSnapshot_);pthread_mutex_unlock(&dataMutex_);if(sem_post(&detectionJobs_)!=0&&callback_)callback_({"runtime.error","sem_post detection failed: "+std::string(std::strerror(errno)),0});if(sem_post(&analyticsJobs_)!=0&&callback_)callback_({"runtime.error","sem_post analytics failed: "+std::string(std::strerror(errno)),0});}
void PosixRuntime::stop(){if(!mutexReady_&&!started_)return;stopping_=true;if(detectionSemReady_)sem_post(&detectionJobs_);if(analyticsSemReady_)sem_post(&analyticsJobs_);if(started_){pthread_join(detectionThread_,nullptr);pthread_join(analyticsThread_,nullptr);}started_=false;if(detectionSemReady_){sem_destroy(&detectionJobs_);detectionSemReady_=false;}if(analyticsSemReady_){sem_destroy(&analyticsJobs_);analyticsSemReady_=false;}if(mutexReady_){pthread_mutex_destroy(&dataMutex_);mutexReady_=false;}}
bool PosixRuntime::running()const{return started_&&!stopping_;}
void* PosixRuntime::detectionEntry(void*p){static_cast<PosixRuntime*>(p)->detectionLoop();return nullptr;}
void* PosixRuntime::analyticsEntry(void*p){static_cast<PosixRuntime*>(p)->analyticsLoop();return nullptr;}
void PosixRuntime::detectionLoop(){while(true){while(sem_wait(&detectionJobs_)!=0&&errno==EINTR){};pthread_mutex_lock(&dataMutex_);if(stopping_&&detectionQueue_.empty()){pthread_mutex_unlock(&dataMutex_);break;}if(detectionQueue_.empty()){pthread_mutex_unlock(&dataMutex_);continue;}GraphModel m=std::move(detectionQueue_.front());detectionQueue_.pop_front();pthread_mutex_unlock(&dataMutex_);const bool single=DeadlockDetector::allResourcesSingleInstance(m);double ms=0;bool deadlock=false;if(single){auto r=DeadlockDetector::detectSingleInstanceCycles(m);ms=r.metrics.elapsedMilliseconds;deadlock=r.deadlockDetected;}else{auto r=DeadlockDetector::detectMultipleInstances(m);ms=r.metrics.elapsedMilliseconds;deadlock=r.deadlockDetected;}if(callback_)callback_({"detection.worker","Background pthread check: "+std::string(deadlock?"a deadlock is present (press Detect deadlock for the full analysis)":"no deadlock"),ms});}}
void PosixRuntime::analyticsLoop(){while(true){while(sem_wait(&analyticsJobs_)!=0&&errno==EINTR){};pthread_mutex_lock(&dataMutex_);if(stopping_&&analyticsQueue_.empty()){pthread_mutex_unlock(&dataMutex_);break;}if(analyticsQueue_.empty()){pthread_mutex_unlock(&dataMutex_);continue;}GraphModel m=std::move(analyticsQueue_.front());analyticsQueue_.pop_front();pthread_mutex_unlock(&dataMutex_);const auto bytes=sizeof(m)+m.processes.size()*sizeof(ProcessNode)+m.resources.size()*sizeof(ResourceNode)+m.edges.size()*sizeof(GraphEdge);const double density=m.processes.empty()?0.0:double(m.edges.size())/double(m.processes.size());if(callback_)callback_({"analytics.worker","Graph analytics completed: "+std::to_string(m.processes.size())+" processes, "+std::to_string(m.resources.size())+" resources, estimated "+std::to_string(bytes)+" bytes; edge/process ratio "+std::to_string(density),double(bytes)});}}
}

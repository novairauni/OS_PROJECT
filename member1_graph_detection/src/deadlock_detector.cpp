#include "deadlock_detector.h"
#include "graph_validator.h"
#include <algorithm>
#include <chrono>
#include <functional>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <unordered_map>

namespace ds::graph {
namespace {
std::string pk(int id){return "P:"+std::to_string(id);} std::string rk(int id){return "R:"+std::to_string(id);}
std::size_t estimate(const GraphModel&m){return sizeof(m)+m.processes.size()*sizeof(ProcessNode)+m.resources.size()*sizeof(ResourceNode)+m.edges.size()*sizeof(GraphEdge);}
bool leq(const std::vector<int>&a,const std::vector<int>&b){if(a.size()!=b.size())return false;for(std::size_t i=0;i<a.size();++i)if(a[i]>b[i])return false;return true;}
}
bool DeadlockDetector::allResourcesSingleInstance(const GraphModel&m){return !m.resources.empty()&&std::all_of(m.resources.begin(),m.resources.end(),[](const auto&r){return r.instances==1;});}
CycleResult DeadlockDetector::detectSingleInstanceCycles(const GraphModel&m){
    CycleResult out; const auto start=std::chrono::steady_clock::now();
    const auto valid=GraphValidator::validate(m); if(!valid.valid){out.status=DetectionStatus::InvalidGraph;out.explanation="Cannot detect deadlock: graph validation failed.";return out;}
    if(!allResourcesSingleInstance(m)){out.status=DetectionStatus::NotApplicable;out.explanation="DFS cycle detection is valid only when every resource type has exactly one instance. Use matrix detection for this graph.";return out;}
    struct Arc { std::string to; std::size_t edgeIndex; };
    // Nodes in model order (processes, then resources) so results do not depend on hashing.
    std::vector<std::string> order; std::unordered_map<std::string,std::vector<Arc>> adj;
    for(const auto&p:m.processes){order.push_back(pk(p.id));adj[pk(p.id)];}
    for(const auto&r:m.resources){order.push_back(rk(r.id));adj[rk(r.id)];}
    for(std::size_t edgeIndex=0;edgeIndex<m.edges.size();++edgeIndex){const auto&e=m.edges[edgeIndex];const auto from=e.kind==EdgeKind::Request?pk(e.processId):rk(e.resourceId);const auto to=e.kind==EdgeKind::Request?rk(e.resourceId):pk(e.processId);adj[from].push_back({to,edgeIndex});++out.metrics.processedEdges;}
    // 1) DFS over every start node. Each back edge closes one cycle; record it and keep searching.
    constexpr std::size_t maxStoredCycles=64;
    std::unordered_map<std::string,int> color; std::vector<std::string> path; std::vector<std::size_t> pathEdges; std::size_t backEdges=0;
    std::function<void(const std::string&)> dfs=[&](const std::string&u){color[u]=1;path.push_back(u);++out.metrics.visitedNodes;
        for(const auto&arc:adj[u]){const auto&v=arc.to;
            if(color[v]==0){pathEdges.push_back(arc.edgeIndex);dfs(v);pathEdges.pop_back();}
            else if(color[v]==1){auto it=std::find(path.begin(),path.end(),v);if(it==path.end())continue;++backEdges;
                if(out.cycles.size()<maxStoredCycles){std::vector<std::string> keys(it,path.end());keys.push_back(v);out.cycles.push_back(keys);
                    if(out.cycleNodeKeys.empty()){const auto cycleStart=static_cast<std::size_t>(std::distance(path.begin(),it));out.cycleNodeKeys=keys;for(std::size_t i=cycleStart;i<pathEdges.size();++i)out.cycleEdgeIndices.push_back(pathEdges[i]);out.cycleEdgeIndices.push_back(arc.edgeIndex);}}}}
        path.pop_back();color[u]=2;};
    for(const auto&key:order)if(color[key]==0)dfs(key);
    // 2) Every node on ANY cycle = nodes of strongly connected components that contain a cycle (Tarjan).
    std::unordered_map<std::string,int> index,low,comp; std::unordered_map<std::string,bool> onStack; std::vector<std::string> stack; int counter=0,compCount=0; std::vector<std::size_t> compSize;
    std::function<void(const std::string&)> tarjan=[&](const std::string&u){index[u]=low[u]=++counter;stack.push_back(u);onStack[u]=true;
        for(const auto&arc:adj[u]){const auto&v=arc.to;if(!index.count(v)){tarjan(v);low[u]=std::min(low[u],low[v]);}else if(onStack[v])low[u]=std::min(low[u],index[v]);}
        if(low[u]==index[u]){std::size_t size=0;while(true){auto w=stack.back();stack.pop_back();onStack[w]=false;comp[w]=compCount;++size;if(w==u)break;}compSize.push_back(size);++compCount;}};
    for(const auto&key:order)if(!index.count(key))tarjan(key);
    std::set<int> cyclicComps; for(std::size_t e=0;e<m.edges.size();++e){const auto&ed=m.edges[e];const auto a=ed.kind==EdgeKind::Request?pk(ed.processId):rk(ed.resourceId);const auto b=ed.kind==EdgeKind::Request?rk(ed.resourceId):pk(ed.processId);
        if(comp[a]==comp[b]&&(compSize[comp[a]]>1||a==b)){cyclicComps.insert(comp[a]);out.allCycleEdgeIndices.push_back(e);}}
    for(const auto&key:order)if(cyclicComps.count(comp[key])){out.allCycleNodeKeys.push_back(key);if(key.rfind("P:",0)==0)out.cycleProcessIds.push_back(std::stoi(key.substr(2)));else out.resourceIds.push_back(std::stoi(key.substr(2)));}
    std::sort(out.cycleProcessIds.begin(),out.cycleProcessIds.end());std::sort(out.resourceIds.begin(),out.resourceIds.end());
    out.deadlockDetected=!out.allCycleNodeKeys.empty();
    // 3) Deadlocked processes: with single-instance resources the cycle members are deadlocked, and so is any
    //    resource-holding process that waits (directly or transitively) on them. The matrix detection algorithm
    //    computes exactly that set, so both modes now agree on the same graph.
    if(out.deadlockDetected){out.processIds=detectMultipleInstances(m).deadlockedProcessIds;for(int id:out.cycleProcessIds)if(std::find(out.processIds.begin(),out.processIds.end(),id)==out.processIds.end())out.processIds.push_back(id);std::sort(out.processIds.begin(),out.processIds.end());}
    out.metrics.detectedCycles=backEdges;out.metrics.detectedProcesses=out.processIds.size();out.metrics.estimatedMemoryBytes=estimate(m)+adj.size()*64+m.edges.size()*32;
    out.explanation=out.deadlockDetected?"Directed cycle(s) were found in the single-instance resource-allocation graph. Every cycle is highlighted; deadlocked processes are the cycle members plus any resource-holding process that waits on them.":"No directed cycle was found. Under the single-instance model, this graph has no deadlock.";
    out.metrics.elapsedMilliseconds=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();return out;
}
MatrixResult DeadlockDetector::detectMultipleInstances(const GraphModel&m){
    MatrixResult out;const auto start=std::chrono::steady_clock::now();const auto valid=GraphValidator::validate(m);if(!valid.valid){out.status=DetectionStatus::InvalidGraph;out.explanation="Cannot detect deadlock: graph validation failed.";return out;}
    std::vector<int> pids,rids,total,available;for(const auto&p:m.processes)pids.push_back(p.id);for(const auto&r:m.resources){rids.push_back(r.id);total.push_back(r.instances);}
    std::vector<std::vector<int>> allocation(pids.size(),std::vector<int>(rids.size(),0)),request=allocation;
    for(const auto&e:m.edges){const auto pi=static_cast<std::size_t>(std::find(pids.begin(),pids.end(),e.processId)-pids.begin());const auto ri=static_cast<std::size_t>(std::find(rids.begin(),rids.end(),e.resourceId)-rids.begin());if(pi>=pids.size()||ri>=rids.size())continue;if(e.kind==EdgeKind::Allocation)allocation[pi][ri]+=e.quantity;else request[pi][ri]+=e.quantity;}
    available=total;for(std::size_t j=0;j<rids.size();++j)for(std::size_t i=0;i<pids.size();++i)available[j]-=allocation[i][j];
    std::vector<int> work=available;std::vector<bool> finish(pids.size(),false);
    for(std::size_t i=0;i<pids.size();++i)if(std::all_of(allocation[i].begin(),allocation[i].end(),[](int x){return x==0;}))finish[i]=true;
    out.initialWork=work;out.initialFinish=finish;
    bool progress=true;while(progress){progress=false;for(std::size_t i=0;i<pids.size();++i){if(finish[i])continue;++out.metrics.visitedNodes;if(leq(request[i],work)){MatrixTraceStep step;step.processId=pids[i];step.workBefore=work;for(std::size_t j=0;j<work.size();++j)work[j]+=allocation[i][j];finish[i]=true;step.workAfter=work;step.finishAfter=finish;out.trace.push_back(std::move(step));progress=true;}}}
    for(std::size_t i=0;i<pids.size();++i)if(!finish[i]){out.deadlockedProcessIds.push_back(pids[i]);for(std::size_t j=0;j<rids.size();++j)if(allocation[i][j]>0||request[i][j]>0)out.involvedResourceIds.push_back(rids[j]);}
    std::sort(out.involvedResourceIds.begin(),out.involvedResourceIds.end());out.involvedResourceIds.erase(std::unique(out.involvedResourceIds.begin(),out.involvedResourceIds.end()),out.involvedResourceIds.end());
    out.deadlockDetected=!out.deadlockedProcessIds.empty();out.metrics.processedEdges=m.edges.size();out.resourceIds=rids;out.finalFinish=finish;out.metrics.detectedProcesses=out.deadlockedProcessIds.size();out.metrics.detectedCycles=0;out.metrics.estimatedMemoryBytes=estimate(m)+(allocation.size()+request.size())*rids.size()*sizeof(int);
    out.explanation=out.deadlockDetected?"The matrix detection algorithm stopped with unfinished processes. These processes cannot complete using the currently available resources and the modeled outstanding requests.":"Every process could finish (or had no allocated resources initially). No deadlocked process remains under the multiple-instance model.";
    out.metrics.elapsedMilliseconds=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();return out;
}
}

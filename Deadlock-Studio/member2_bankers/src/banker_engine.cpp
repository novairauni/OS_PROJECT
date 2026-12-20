#include "banker_engine.h"
#include <algorithm>
#include <chrono>
#include <numeric>
#include <sstream>
#include <unordered_set>

namespace ds::banker {
namespace {
bool allNonNegative(const std::vector<int>& v) { return std::all_of(v.begin(), v.end(), [](int x){ return x >= 0; }); }
bool leq(const std::vector<int>& a, const std::vector<int>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t j=0;j<a.size();++j) if (a[j] > b[j]) return false;
    return true;
}
std::vector<int> add(const std::vector<int>& a,const std::vector<int>& b) {
    std::vector<int> out(a.size()); for(std::size_t j=0;j<a.size();++j) out[j]=a[j]+b[j]; return out;
}
}
std::size_t estimateMemory(const State& s) {
    std::size_t n=sizeof(State)+(s.processIds.capacity()+s.resourceIds.capacity()+s.total.capacity()+s.available.capacity())*sizeof(int);
    for(const auto* m : {&s.allocation,&s.maximum,&s.need}) { n += m->capacity()*sizeof(std::vector<int>); for(const auto& r:*m)n+=r.capacity()*sizeof(int); }
    n += s.request.capacity()*sizeof(std::vector<int>); for(const auto& r:s.request)n+=r.capacity()*sizeof(int);
    return n;
}
bool validate(const State& s,std::string& error) {
    const auto p=s.processIds.size(), r=s.resourceIds.size();
    if(s.version==0){error="Snapshot version must be positive.";return false;}
    if(p==0 || r==0){error="At least one process and one resource type are required.";return false;}
    auto unique=[](const std::vector<int>& ids){std::unordered_set<int>x;for(int id:ids)if(id<=0||!x.insert(id).second)return false;return true;};
    if(!unique(s.processIds)){error="Process IDs must be positive and unique.";return false;}
    if(!unique(s.resourceIds)){error="Resource IDs must be positive and unique.";return false;}
    if(s.total.size()!=r||s.available.size()!=r||s.allocation.size()!=p||s.maximum.size()!=p||s.need.size()!=p||s.request.size()!=p){error="Matrix/vector dimensions do not match process and resource counts.";return false;}
    if(!allNonNegative(s.total)){error="Total values cannot be negative.";return false;}
    for(std::size_t i=0;i<p;++i)if(s.allocation[i].size()!=r||s.maximum[i].size()!=r||s.need[i].size()!=r||s.request[i].size()!=r){error="Every Allocation, Max and Need row must have one value per resource.";return false;}
    // Specific, actionable checks first (they explain WHY a derived Need/Available went negative).
    for(std::size_t i=0;i<p;++i)for(std::size_t j=0;j<r;++j){
        if(s.allocation[i][j]>s.maximum[i][j]){error="Allocation exceeds Max for process P"+std::to_string(s.processIds[i])+" at R"+std::to_string(s.resourceIds[j])+" ("+std::to_string(s.allocation[i][j])+" > "+std::to_string(s.maximum[i][j])+").";return false;}
}
    for(std::size_t j=0;j<r;++j){long long sum=0;for(std::size_t i=0;i<p;++i)sum+=s.allocation[i][j];if(sum>s.total[j]){error="Total allocated instances exceed Total for resource R"+std::to_string(s.resourceIds[j])+" ("+std::to_string(sum)+" allocated > "+std::to_string(s.total[j])+"), which would make Available negative ("+std::to_string(s.total[j]-sum)+").";return false;}}
    if(!allNonNegative(s.available)){error="Available values cannot be negative.";return false;}
    for(std::size_t j=0;j<r;++j)if(s.available[j]>s.total[j]){error="Available cannot exceed Total for resource R"+std::to_string(s.resourceIds[j])+".";return false;}
    for(std::size_t i=0;i<p;++i)for(std::size_t j=0;j<r;++j){
        if(s.maximum[i][j]>s.total[j]){error="Max claim of P"+std::to_string(s.processIds[i])+" for R"+std::to_string(s.resourceIds[j])+" ("+std::to_string(s.maximum[i][j])+") exceeds Total ("+std::to_string(s.total[j])+"); a process may never claim more than exists.";return false;}}
    std::vector<int> allocated(r,0);
    for(std::size_t i=0;i<p;++i){
        if(!allNonNegative(s.allocation[i])||!allNonNegative(s.maximum[i])||!allNonNegative(s.need[i])||!allNonNegative(s.request[i])){error="Matrix values cannot be negative.";return false;}
        for(std::size_t j=0;j<r;++j){
            if(s.need[i][j]!=s.maximum[i][j]-s.allocation[i][j]){error="Need must equal Max - Allocation for every cell.";return false;}
            if(allocated[j]>s.total[j]-s.allocation[i][j]){error="Total allocated instances exceed Total for resource R"+std::to_string(s.resourceIds[j])+".";return false;}
            allocated[j]+=s.allocation[i][j];
        }
    }
    for(std::size_t j=0;j<r;++j)if(allocated[j]+s.available[j]!=s.total[j]){error="Allocation + Available must equal Total for resource R"+std::to_string(s.resourceIds[j])+".";return false;}
    error.clear();return true;
}
State makeDefaultSafeState(){
    State s; s.version=1; s.processIds={1,2,3,4,5};s.resourceIds={1,2,3};s.total={10,5,7};s.available={3,3,2};
    s.allocation={{0,1,0},{2,0,0},{3,0,2},{2,1,1},{0,0,2}};
    s.maximum={{7,5,3},{3,2,2},{9,0,2},{2,2,2},{4,3,3}};
    s.need.resize(s.processIds.size(),std::vector<int>(s.resourceIds.size()));s.request.resize(s.processIds.size(),std::vector<int>(s.resourceIds.size(),0));
    for(std::size_t i=0;i<s.processIds.size();++i)for(std::size_t j=0;j<s.resourceIds.size();++j)s.need[i][j]=s.maximum[i][j]-s.allocation[i][j];
    return s;
}
SafetyResult safetyCheck(const State& s){
    SafetyResult out;std::string error;if(!validate(s,error)){out.explanation="Invalid state: "+error;return out;}
    const auto start=std::chrono::steady_clock::now();const auto p=s.processIds.size();
    std::vector<int> work=s.available;std::vector<bool> finish(p,false);out.metrics.safetyChecks=1;
    bool progress=true;
    while(progress){progress=false;for(std::size_t i=0;i<p;++i){if(finish[i])continue;
        if(leq(s.need[i],work)){SafetyStep step;step.processId=s.processIds[i];step.workBefore=work;step.need=s.need[i];step.allocation=s.allocation[i];work=add(work,s.allocation[i]);finish[i]=true;step.workAfter=work;step.finishAfter=finish;out.trace.push_back(std::move(step));out.safeSequence.push_back(s.processIds[i]);progress=true;}
    }}
    out.finish=finish;out.finalWork=work;out.safe=std::all_of(finish.begin(),finish.end(),[](bool x){return x;});
    for(std::size_t i=0;i<p;++i)if(!finish[i]){out.unfinishedProcesses.push_back(s.processIds[i]);for(std::size_t j=0;j<work.size();++j)if(s.need[i][j]>work[j]){out.unfinishedReasons.push_back("P"+std::to_string(s.processIds[i])+" Need "+std::to_string(s.need[i][j])+" > Work "+std::to_string(work[j])+" at R"+std::to_string(s.resourceIds[j]));break;}}
    if(!out.safe)out.metrics.unsafeStates=1;
    out.explanation=out.safe?"Safe state: every process can finish in the displayed sequence.":"Unsafe state: no remaining process has Need <= Work. This does not by itself prove an existing deadlock.";
    if(!out.safe){std::string why;for(const auto&line:out.unfinishedReasons)why+=(why.empty()?"":"; ")+line;out.explanation+=" Blocked: "+why+".";}
    out.metrics.elapsedMilliseconds=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();out.metrics.estimatedBytes=estimateMemory(s)+p*(sizeof(bool)+sizeof(int));return out;
}
RequestResult requestResources(State& s,int pid,const std::vector<int>& req){
    RequestResult out;out.beforeVersion=s.version;out.afterVersion=s.version;out.availableBefore=s.available;out.availableAfter=s.available;std::string error;
    auto it=std::find(s.processIds.begin(),s.processIds.end(),pid);
    if(it==s.processIds.end()){out.reason="Unknown process ID.";return out;}
    const auto i=static_cast<std::size_t>(it-s.processIds.begin()),r=s.resourceIds.size();
    if(i<s.allocation.size()){out.allocationBefore=s.allocation[i];out.allocationAfter=s.allocation[i];}if(i<s.need.size()){out.needBefore=s.need[i];out.needAfter=s.need[i];}
    if(req.size()!=r){out.reason="Request vector dimension must equal the number of resource types.";return out;}
    out.requested=req;
    if(!allNonNegative(req)){out.reason="Request values cannot be negative.";return out;}
    if(!validate(s,error)){out.reason="Current state is invalid: "+error;return out;}
    if(!leq(req,s.need[i])){out.safety.metrics.denials=1;out.reason="Denied: request exceeds this process's remaining Need (Max - Allocation).";return out;}
    if(!leq(req,s.available)){out.safety.metrics.denials=1;out.reason="Denied: insufficient currently Available resources.";return out;}
    const bool zeroRequest=std::all_of(req.begin(),req.end(),[](int x){return x==0;});
    const auto oldAvailable=s.available,oldAllocation=s.allocation[i],oldNeed=s.need[i];out.needBefore=oldNeed;
    for(std::size_t j=0;j<r;++j){s.available[j]-=req[j];s.allocation[i][j]+=req[j];s.need[i][j]-=req[j];}
    out.safety=safetyCheck(s);out.safetyRan=true;
    if(out.safety.safe){out.granted=true;out.safety.metrics.grants=1;
        // Version increments only on a committed change; an all-zero request changes nothing.
        if(zeroRequest){out.reason="Granted: nothing was requested, so the state and its version are unchanged.";}
        else{++s.version;out.reason="Granted: tentative allocation preserves a safe state.";}
        out.afterVersion=s.version;}
    else {s.available=oldAvailable;s.allocation[i]=oldAllocation;s.need[i]=oldNeed;out.rolledBack=true;out.safety.metrics.denials=1;out.safety.metrics.rollbacks=1;
        // Tell the user whether THIS request caused the unsafe state or the state was already unsafe before it.
        out.stateWasAlreadyUnsafe=zeroRequest||!safetyCheck(s).safe;
        out.reason=out.stateWasAlreadyUnsafe?"Denied: the current state is already unsafe before this request, so no request can be granted until resources are released; exact previous state kept.":"Denied: tentative allocation is unsafe; exact previous state restored.";}
    out.availableAfter=s.available;out.allocationBefore=oldAllocation;out.allocationAfter=s.allocation[i];out.needAfter=s.need[i];return out;
}
}

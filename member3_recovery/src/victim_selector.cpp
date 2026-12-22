#include "victim_selector.h"
#include "recovery_validator.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>
namespace ds::recovery {
namespace {
const ProcessProfile& profileFor(const Input& in,int pid){return *std::find_if(in.profiles.begin(),in.profiles.end(),[&](const auto&p){return p.processId==pid;});}
const ResourceInfo* resourceFor(const Input& in,int rid){auto i=std::find_if(in.resources.begin(),in.resources.end(),[&](const auto&r){return r.id==rid;});return i==in.resources.end()?nullptr:&*i;}
Selection scoreCandidates(const Input& in) {
    Selection out; std::string error; if(!validateInput(in,error))return out;
    const auto& s=in.state; const double sumW=in.weights.priority+in.weights.completedWork+in.weights.allocatedResources+in.weights.restartCost+in.weights.importance;
    int maxPriority=1; double maxWork=0,maxRestart=0,maxImportance=0,maxAllocation=0;
    for(const auto&p:in.profiles){maxPriority=std::max(maxPriority,p.priority);maxWork=std::max(maxWork,p.completedWork);maxRestart=std::max(maxRestart,p.restartCost);maxImportance=std::max(maxImportance,p.importance);}
    for(std::size_t i=0;i<s.processIds.size();++i){double weightedAlloc=0;for(std::size_t j=0;j<s.resourceIds.size();++j){auto*r=resourceFor(in,s.resourceIds[j]);const bool eligible=in.scoringAction==RecoveryAction::Terminate||(r&&r->preemptible);if(eligible)weightedAlloc+=s.allocation[i][j]*(r?r->releaseWeight:1.0);}maxAllocation=std::max(maxAllocation,weightedAlloc);}
    const double denom=std::max(1.0,maxAllocation);
    for(int pid:in.deadlock.deadlockedProcessIds){auto it=std::find(s.processIds.begin(),s.processIds.end(),pid);if(it==s.processIds.end())continue;std::size_t i=static_cast<std::size_t>(it-s.processIds.begin());const auto&p=profileFor(in,pid);VictimScore v;v.processId=pid;v.releasableByResource.resize(s.resourceIds.size());v.blockedByNonPreemptible.resize(s.resourceIds.size());
        for(std::size_t j=0;j<s.resourceIds.size();++j){const int amount=s.allocation[i][j];auto*r=resourceFor(in,s.resourceIds[j]);const bool eligible=in.scoringAction==RecoveryAction::Terminate||(r&&r->preemptible);v.releasableByResource[j]=eligible?amount:0;v.blockedByNonPreemptible[j]=eligible?0:amount;if(eligible)v.weightedResourcesReleased+=amount*(r?r->releaseWeight:1.0);}
        const double priorityPenalty=maxPriority?double(p.priority)/maxPriority:0.0;const double workPenalty=maxWork?p.completedWork/maxWork:0.0;const double allocPenalty=v.weightedResourcesReleased/denom;const double restartPenalty=maxRestart?p.restartCost/maxRestart:0.0;const double importancePenalty=maxImportance?p.importance/maxImportance:0.0;
        v.minimumCost=(in.weights.priority*priorityPenalty+in.weights.completedWork*workPenalty+in.weights.allocatedResources*allocPenalty+in.weights.restartCost*restartPenalty+in.weights.importance*importancePenalty)/sumW;
        v.recoveryCost=v.minimumCost;v.efficiency=v.recoveryCost==0?(v.weightedResourcesReleased>0?std::numeric_limits<double>::infinity():0.0):v.weightedResourcesReleased/v.recoveryCost;
        v.explanation="Cost combines normalized priority, completed work, allocated-resource burden, restart cost and process importance using the configured weights.";out.candidates.push_back(std::move(v));
    }
    return out;
}
int pickMinimumCost(const Selection&out){if(out.candidates.empty())return -1;
    auto cost=std::min_element(out.candidates.begin(),out.candidates.end(),[](const auto&a,const auto&b){if(std::abs(a.minimumCost-b.minimumCost)>1e-12)return a.minimumCost<b.minimumCost;return a.processId<b.processId;});return cost->processId;
}
int pickMaximumRelease(const Selection&out){if(out.candidates.empty())return -1;
    auto eff=std::max_element(out.candidates.begin(),out.candidates.end(),[](const auto&a,const auto&b){if(std::abs(a.efficiency-b.efficiency)>1e-12)return a.efficiency<b.efficiency;if(std::abs(a.recoveryCost-b.recoveryCost)>1e-12)return a.recoveryCost>b.recoveryCost;return a.processId>b.processId;});return eff->processId;
}
}
Selection selectVictims(const Input& in){Selection out=scoreCandidates(in);out.minimumCostVictim=pickMinimumCost(out);out.maximumEfficiencyVictim=pickMaximumRelease(out);return out;}
int selectMinimumCostVictim(const Input& in){return pickMinimumCost(scoreCandidates(in));}
int selectMaximumReleaseVictim(const Input& in){return pickMaximumRelease(scoreCandidates(in));}
}

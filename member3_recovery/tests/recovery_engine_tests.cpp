#include "recovery_engine.h"
#include "recovery_validator.h"
#include "victim_selector.h"
#include <cassert>
#include <algorithm>
#include <iostream>
#include <cmath>
using namespace ds;using namespace ds::recovery;
static Input deadlocked(){Input x;auto&s=x.state;s.version=7;s.processIds={1,2};s.resourceIds={1,2};s.total={1,1};s.available={0,0};s.allocation={{1,0},{0,1}};s.maximum={{1,1},{1,1}};s.need={{0,1},{1,0}};s.request={{0,1},{1,0}};x.deadlock.deadlockDetected=true;x.deadlock.mode=DetectionMode::MultipleInstanceMatrix;x.deadlock.deadlockedProcessIds={1,2};x.deadlock.involvedResourceIds={1,2};x.deadlock.snapshotVersion=7;x.deadlock.explanation="Two-process circular wait";x.profiles={{1,1,.2,.5,.5},{2,5,.9,2,2}};x.resources={{1,"R1",1,0,true,1.0},{2,"R2",1,0,false,1.5}};return x;}
int main(){
 {auto x=deadlocked();std::string e;assert(validateInput(x,e));auto s=selectVictims(x);assert(s.candidates.size()==2);assert(s.minimumCostVictim==1);assert(s.maximumEfficiencyVictim>0);}
 {auto x=deadlocked();x.weights={1,0,0,0,0};x.profiles={{1,0,0,0,0},{2,0,0,0,0}};auto s=selectVictims(x);assert(s.minimumCostVictim==1);assert(s.maximumEfficiencyVictim==1);assert(std::isinf(s.candidates[0].efficiency));}
 {auto x=deadlocked();x.weights={1,0,0,0,0};x.profiles={{1,0,0,0,0},{2,0,0,0,0}};x.resources[0].releaseWeight=0;x.resources[1].releaseWeight=0;auto s=selectVictims(x);assert(s.candidates[0].efficiency==0.0);}
 {auto x=deadlocked();auto r=executeRecovery(x,{1},RecoveryAction::Terminate,"Minimum Recovery Cost");assert(r.successful&&r.resolved);assert(r.afterVersion==8);assert(r.updatedState.available[0]==1);assert(r.updatedState.allocation[0][0]==0);assert(r.selectedVictims.size()==1);}
 {auto x=deadlocked();auto r=executeRecovery(x,{1,2},RecoveryAction::Terminate,"Manual override");assert(r.successful&&r.resolved);assert(r.updatedState.available[0]==1&&r.updatedState.available[1]==1);}
 {auto x=deadlocked();x.scoringAction=RecoveryAction::Preempt;auto scores=selectVictims(x);assert(scores.candidates.size()==2);auto p2=std::find_if(scores.candidates.begin(),scores.candidates.end(),[](const auto&v){return v.processId==2;});assert(p2!=scores.candidates.end()&&p2->weightedResourcesReleased==0.0);auto r=executeRecovery(x,{1},RecoveryAction::Preempt,"Maximum Resource Release per Cost");assert(r.successful&&r.resolved);assert(r.updatedState.available[0]==1);assert(r.updatedState.allocation[0][0]==0);assert(r.updatedState.allocation[1][1]==1);assert(r.updatedProfiles[0].completedWork==0.0);assert(r.restartedProcessIds.size()==1);}
 {auto x=deadlocked();x.restartPolicy=RestartPolicy::PreserveProgress;auto r=executeRecovery(x,{1},RecoveryAction::Preempt,"Preserve progress");assert(r.successful&&r.updatedProfiles[0].completedWork==.2&&r.restartedProcessIds.empty());}
 {auto x=deadlocked();x.resources[0].preemptible=false;auto r=executeRecovery(x,{1},RecoveryAction::Preempt,"Manual override");assert(!r.successful);assert(r.afterVersion==7);assert(r.updatedState.available==x.state.available);}
 {auto x=deadlocked();x.deadlock.snapshotVersion=6;std::string e;assert(!validateInput(x,e));assert(e.find("stale")!=std::string::npos);}
 {auto x=deadlocked();x.profiles[0].restartCost=-1;std::string e;assert(!validateInput(x,e));}
 {auto x=deadlocked();auto r=executeRecovery(x,{99},RecoveryAction::Terminate,"invalid");assert(!r.successful);assert(r.updatedState.version==7);}
 std::cout<<"PASS: recovery validation, both victim strategies, single/multiple victim termination, preemption eligibility, restart policies, versioning and rollback safeguards\n";return 0;
}

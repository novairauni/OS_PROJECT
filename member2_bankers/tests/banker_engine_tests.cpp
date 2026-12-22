#include "banker_engine.h"
#include <cassert>
#include <iostream>
using namespace ds::banker;

int main(){
    auto s=makeDefaultSafeState();std::string error;assert(validate(s,error));
    auto safe=safetyCheck(s);assert(safe.safe);assert((safe.safeSequence==std::vector<int>{2,4,5,1,3}));assert(safe.finish.size()==5);assert(safe.metrics.elapsedMilliseconds>=0.0);assert(safe.metrics.estimatedBytes>0);

    // A request that is within Need and Available and preserves safety commits.
    auto before=s;auto granted=requestResources(s,2,{1,0,2});assert(granted.granted);assert(!granted.rolledBack);assert(s.version==before.version+1);assert(s.available[0]==2&&s.available[2]==0);assert(s.allocation[1][0]==3&&s.allocation[1][2]==2);

    // Request greater than Need is rejected before tentative mutation.
    auto unchanged=s;auto tooMuch=requestResources(s,2,{99,0,0});assert(!tooMuch.granted&&!tooMuch.rolledBack);assert(tooMuch.reason.find("Need")!=std::string::npos);assert(s.available==unchanged.available&&s.allocation==unchanged.allocation&&s.need==unchanged.need&&s.version==unchanged.version);

    // Request within Need but greater than Available is rejected.
    auto unavailable=requestResources(s,1,{4,0,0});assert(!unavailable.granted&&!unavailable.rolledBack);assert(unavailable.reason.find("Available")!=std::string::npos);assert(s.available==unchanged.available&&s.allocation==unchanged.allocation&&s.need==unchanged.need&&s.version==unchanged.version);

    // Invalid process, dimensions and negative quantities are rejected.
    assert(!requestResources(s,999,{0,0,0}).granted);
    assert(!requestResources(s,1,{0,0}).granted);
    assert(!requestResources(s,1,{-1,0,0}).granted);

    // Unsafe tentative allocation is rolled back exactly, including Need and version.
    State unsafe;unsafe.version=1;unsafe.processIds={1,2};unsafe.resourceIds={1};unsafe.total={2};unsafe.available={0};unsafe.allocation={{1},{1}};unsafe.maximum={{2},{2}};unsafe.need={{1},{1}};unsafe.request={{0},{0}};
    auto ur=safetyCheck(unsafe);assert(!ur.safe&&ur.unfinishedProcesses.size()==2);
    auto rollbackState=unsafe;auto rollback=requestResources(unsafe,1,{0});assert(!rollback.granted);assert(rollback.rolledBack);assert(rollback.needBefore==rollbackState.need[0]&&rollback.needAfter==rollbackState.need[0]);assert(unsafe.available==rollbackState.available&&unsafe.allocation==rollbackState.allocation&&unsafe.need==rollbackState.need&&unsafe.request==rollbackState.request&&unsafe.version==rollbackState.version);

    // A zero-allocation process with zero Need can finish immediately.
    State zero;zero.version=1;zero.processIds={7};zero.resourceIds={9};zero.total={0};zero.available={0};zero.allocation={{0}};zero.maximum={{0}};zero.need={{0}};zero.request={{0}};assert(validate(zero,error));auto zeroResult=safetyCheck(zero);assert(zeroResult.safe&&zeroResult.safeSequence==std::vector<int>{7});

    // Invariant violations must be surfaced, not silently repaired.
    State bad=s;bad.need[0][0]++;assert(!validate(bad,error));
    State over=s;over.available[0]++;assert(!validate(over,error));
    State negative=s;negative.allocation[0][0]=-1;assert(!validate(negative,error));
    State duplicate=s;duplicate.processIds[1]=duplicate.processIds[0];assert(!validate(duplicate,error));
    State badDimensions=s;badDimensions.request.pop_back();assert(!validate(badDimensions,error));

    std::cout<<"All Banker engine tests passed.\n";
}

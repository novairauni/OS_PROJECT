#include "recovery_validator.h"
#include "banker_engine.h"
#include <algorithm>
#include <cmath>
#include <set>
namespace ds::recovery {
bool validateInput(const Input& in, std::string& error) {
    if (!ds::banker::validate(in.state, error)) return false;
    if (!in.deadlock.deadlockDetected) { error="A recovery incident requires a confirmed deadlock report."; return false; }
    if (in.deadlock.deadlockedProcessIds.empty()) { error="The deadlock report must identify at least one deadlocked process."; return false; }
    if (in.deadlock.snapshotVersion && in.deadlock.snapshotVersion != in.state.version) { error="Deadlock report is stale: its snapshot version differs from the authoritative resource snapshot."; return false; }
    if (in.profiles.size()!=in.state.processIds.size()) { error="A recovery profile is required for every process in the resource snapshot."; return false; }
    std::set<int> profileIds;
    for (const auto& p:in.profiles) {
        if (!profileIds.insert(p.processId).second || std::find(in.state.processIds.begin(),in.state.processIds.end(),p.processId)==in.state.processIds.end()) { error="Recovery profiles must have unique IDs matching the resource snapshot."; return false; }
        if (p.priority<0 || !std::isfinite(p.completedWork) || p.completedWork<0 || !std::isfinite(p.restartCost) || p.restartCost<0 || !std::isfinite(p.importance) || p.importance<0) { error="Process priority and recovery profile values must be finite and non-negative."; return false; }
    }
    for (double w:{in.weights.priority,in.weights.completedWork,in.weights.allocatedResources,in.weights.restartCost,in.weights.importance}) if (!std::isfinite(w)||w<0) { error="Victim-selection weights must be finite and non-negative."; return false; }
    const double sum=in.weights.priority+in.weights.completedWork+in.weights.allocatedResources+in.weights.restartCost+in.weights.importance;
    if (sum<=0) { error="At least one victim-selection weight must be greater than zero."; return false; }
    std::set<int> resourceIds;
    for (const auto& r:in.resources) {
        auto it=std::find(in.state.resourceIds.begin(),in.state.resourceIds.end(),r.id);
        if (!resourceIds.insert(r.id).second || it==in.state.resourceIds.end() || r.releaseWeight<0 || !std::isfinite(r.releaseWeight)) { error="Resource metadata must use unique snapshot IDs and non-negative finite release weights."; return false; }
        const auto j=static_cast<std::size_t>(it-in.state.resourceIds.begin());
        if(r.totalInstances!=in.state.total[j] || r.availableInstances!=in.state.available[j]) { error="Resource metadata totals/availability must match the authoritative resource snapshot."; return false; }
    }
    if(resourceIds.size()!=in.state.resourceIds.size()) { error="Preemptibility and release-weight metadata is required for every resource type."; return false; }
    std::set<int> reportedProcesses;
    for(int pid:in.deadlock.deadlockedProcessIds) {
        if(!reportedProcesses.insert(pid).second) { error="Deadlock report contains duplicate process IDs."; return false; }
        if(std::find(in.state.processIds.begin(),in.state.processIds.end(),pid)==in.state.processIds.end()) { error="Deadlock report contains a process absent from the authoritative snapshot."; return false; }
    }
    error.clear(); return true;
}
}

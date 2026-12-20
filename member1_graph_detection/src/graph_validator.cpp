#include "graph_validator.h"
#include <cmath>
#include <map>
#include <set>
#include <sstream>
namespace ds::graph {
ValidationResult GraphValidator::validate(const GraphModel& m){
    ValidationResult r; std::set<int> pids,rids;
    for(const auto&p:m.processes){if(p.id<=0)r.errors.push_back("Process IDs must be positive.");if(!pids.insert(p.id).second)r.errors.push_back("Duplicate process ID: "+std::to_string(p.id));if(p.name.empty())r.errors.push_back("A process has an empty name.");}
    for(const auto&x:m.resources){if(x.id<=0)r.errors.push_back("Resource IDs must be positive.");if(!rids.insert(x.id).second)r.errors.push_back("Duplicate resource ID: "+std::to_string(x.id));if(x.name.empty())r.errors.push_back("A resource has an empty name.");if(x.instances<1)r.errors.push_back("Resource "+x.name+" must have at least one instance.");if(!std::isfinite(x.releaseWeight)||x.releaseWeight<0.0)r.errors.push_back("Resource release weight must be a finite number >= 0.");}
    std::set<std::string> unique;
    for(const auto&e:m.edges){
        if(!pids.count(e.processId))r.errors.push_back("Edge references missing process P"+std::to_string(e.processId)+".");
        if(!rids.count(e.resourceId))r.errors.push_back("Edge references missing resource R"+std::to_string(e.resourceId)+".");
        if(e.quantity<=0)r.errors.push_back("Edge quantities must be positive.");
        if(e.kind!=EdgeKind::Request&&e.kind!=EdgeKind::Allocation)r.errors.push_back("Edge kind must be Request or Allocation.");
        const std::string k=std::to_string(e.processId)+":"+std::to_string(e.resourceId)+":"+std::to_string(static_cast<int>(e.kind));
        if(!unique.insert(k).second)r.errors.push_back("Duplicate edge detected for P"+std::to_string(e.processId)+" and R"+std::to_string(e.resourceId)+".");
    }
    for(const auto&res:m.resources){int allocated=0;for(const auto&e:m.edges)if(e.resourceId==res.id&&e.kind==EdgeKind::Allocation)allocated+=e.quantity;if(allocated>res.instances)r.errors.push_back("Allocation exceeds capacity of "+res.name+" ("+std::to_string(allocated)+" allocated / "+std::to_string(res.instances)+" total).");}
    // A request that can never be granted (it would need more instances than exist) is invalid input:
    // detection would otherwise report misleading results (spec section 4: reject, do not repair).
    for(const auto&res:m.resources){std::map<int,int> held,wanted;for(const auto&e:m.edges){if(e.resourceId!=res.id)continue;(e.kind==EdgeKind::Allocation?held:wanted)[e.processId]+=e.quantity;}
        for(const auto&[pid,q]:wanted){if(held[pid]+q>res.instances)r.errors.push_back("P"+std::to_string(pid)+" requests "+std::to_string(q)+" of "+res.name+" while holding "+std::to_string(held[pid])+", but "+res.name+" has only "+std::to_string(res.instances)+" instance(s); the request can never be granted.");}}
    if(m.processes.empty())r.warnings.push_back("No processes are defined.");
    if(m.resources.empty())r.warnings.push_back("No resource types are defined.");
    r.valid=r.errors.empty(); return r;
}
}

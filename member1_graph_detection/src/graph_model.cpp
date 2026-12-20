#include "graph_model.h"
#include <algorithm>
#include <sstream>

namespace ds::graph {
int GraphModelOps::addProcess(GraphModel& m, const std::string& name) {
    while(GraphModelOps::findProcess(m,m.nextProcessId)!=nullptr)++m.nextProcessId;
    const int id=m.nextProcessId++;
    const auto n=name.empty()?"P"+std::to_string(id):name;
    m.processes.push_back({id,n,{120.0+double((id-1)%4)*150.0,100.0+double((id-1)/4)*130.0},1});
    ++m.version; return id;
}
int GraphModelOps::addResource(GraphModel& m, const std::string& name, int instances) {
    while(GraphModelOps::findResource(m,m.nextResourceId)!=nullptr)++m.nextResourceId;
    const int id=m.nextResourceId++;
    const auto n=name.empty()?"R"+std::to_string(id):name;
    m.resources.push_back({id,n,{180.0+double((id-1)%4)*150.0,300.0+double((id-1)/4)*130.0},instances,false,1.0});
    ++m.version; return id;
}
bool GraphModelOps::removeProcess(GraphModel& m,int id) {
    const auto old=m.processes.size();
    m.processes.erase(std::remove_if(m.processes.begin(),m.processes.end(),[&](const auto& x){return x.id==id;}),m.processes.end());
    if(old==m.processes.size()) return false;
    m.edges.erase(std::remove_if(m.edges.begin(),m.edges.end(),[&](const auto& e){return e.processId==id;}),m.edges.end()); ++m.version; return true;
}
bool GraphModelOps::removeResource(GraphModel& m,int id) {
    const auto old=m.resources.size();
    m.resources.erase(std::remove_if(m.resources.begin(),m.resources.end(),[&](const auto& x){return x.id==id;}),m.resources.end());
    if(old==m.resources.size()) return false;
    m.edges.erase(std::remove_if(m.edges.begin(),m.edges.end(),[&](const auto& e){return e.resourceId==id;}),m.edges.end()); ++m.version; return true;
}
bool GraphModelOps::addEdge(GraphModel& m,const GraphEdge& e,std::string& error) {
    if(!findProcess(m,e.processId)){error="Selected process does not exist.";return false;}
    if(!findResource(m,e.resourceId)){error="Selected resource does not exist.";return false;}
    if(e.quantity<=0){error="Edge quantity must be a positive integer.";return false;}
    for(const auto& x:m.edges) if(x.processId==e.processId && x.resourceId==e.resourceId && x.kind==e.kind){error="This edge already exists. Delete it and add it again with the new quantity.";return false;}
    m.edges.push_back(e); ++m.version; return true;
}
bool GraphModelOps::removeEdge(GraphModel& m,std::size_t i){if(i>=m.edges.size())return false;m.edges.erase(m.edges.begin()+static_cast<long>(i));++m.version;return true;}
const ProcessNode* GraphModelOps::findProcess(const GraphModel&m,int id){for(const auto&x:m.processes)if(x.id==id)return &x;return nullptr;}
const ResourceNode* GraphModelOps::findResource(const GraphModel&m,int id){for(const auto&x:m.resources)if(x.id==id)return &x;return nullptr;}
ProcessNode* GraphModelOps::findProcess(GraphModel&m,int id){for(auto&x:m.processes)if(x.id==id)return &x;return nullptr;}
ResourceNode* GraphModelOps::findResource(GraphModel&m,int id){for(auto&x:m.resources)if(x.id==id)return &x;return nullptr;}
}

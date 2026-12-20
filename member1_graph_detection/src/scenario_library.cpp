#include "scenario_library.h"
#include <stdexcept>
namespace ds::graph {
std::vector<ScenarioDescriptor> ScenarioLibrary::list(){return {
 {"no_deadlock","No deadlock","A simple allocation/request graph where the request can be satisfied after a process finishes."},
 {"two_process","Two-process deadlock","Two processes each hold one resource and request the other."},
 {"three_process","Three-process circular wait","Three processes form a directed circular wait."},
 {"multiple_instances","Multiple instances","Multiple-instance resources (matrix detection). The graph contains a cycle P1 → Database slots → P3 → Printer pool → P1, yet there is no deadlock: a cycle alone does not mean deadlock when resources have several instances."},
 {"complex","Complex deadlock","A larger graph containing a deadlocked subset and an independent process."},
 {"contention","Contention without deadlock","Several requests compete, but a completion order exists."}
};}
GraphModel ScenarioLibrary::create(const std::string&id){GraphModel m;m.scenarioName=id;
 if(id=="no_deadlock"){int p1=GraphModelOps::addProcess(m,"P1");int p2=GraphModelOps::addProcess(m,"P2");int r1=GraphModelOps::addResource(m,"R1");int r2=GraphModelOps::addResource(m,"R2");std::string e;GraphModelOps::addEdge(m,{p1,r1,EdgeKind::Allocation,1},e);GraphModelOps::addEdge(m,{p2,r2,EdgeKind::Allocation,1},e);GraphModelOps::addEdge(m,{p1,r2,EdgeKind::Request,1},e);}
 else if(id=="two_process"){int p1=GraphModelOps::addProcess(m,"P1");int p2=GraphModelOps::addProcess(m,"P2");int r1=GraphModelOps::addResource(m,"R1");int r2=GraphModelOps::addResource(m,"R2");std::string e;GraphModelOps::addEdge(m,{p1,r1,EdgeKind::Allocation,1},e);GraphModelOps::addEdge(m,{p2,r2,EdgeKind::Allocation,1},e);GraphModelOps::addEdge(m,{p1,r2,EdgeKind::Request,1},e);GraphModelOps::addEdge(m,{p2,r1,EdgeKind::Request,1},e);}
 else if(id=="three_process"){int p[3],r[3];for(int i=0;i<3;++i){p[i]=GraphModelOps::addProcess(m,"P"+std::to_string(i+1));r[i]=GraphModelOps::addResource(m,"R"+std::to_string(i+1));}std::string e;for(int i=0;i<3;++i){GraphModelOps::addEdge(m,{p[i],r[i],EdgeKind::Allocation,1},e);GraphModelOps::addEdge(m,{p[i],r[(i+1)%3],EdgeKind::Request,1},e);}}
 else if(id=="multiple_instances"){int p1=GraphModelOps::addProcess(m,"P1"),p2=GraphModelOps::addProcess(m,"P2"),p3=GraphModelOps::addProcess(m,"P3");int r1=GraphModelOps::addResource(m,"Printer pool",3),r2=GraphModelOps::addResource(m,"Database slots",2);std::string e;GraphModelOps::addEdge(m,{p1,r1,EdgeKind::Allocation,1},e);GraphModelOps::addEdge(m,{p2,r1,EdgeKind::Allocation,1},e);GraphModelOps::addEdge(m,{p1,r2,EdgeKind::Request,1},e);GraphModelOps::addEdge(m,{p3,r2,EdgeKind::Allocation,1},e);GraphModelOps::addEdge(m,{p2,r2,EdgeKind::Request,1},e);
  // D21: P3 also waits for a printer. This closes a cycle in the graph, but a free printer exists, so it is not a deadlock.
  GraphModelOps::addEdge(m,{p3,r1,EdgeKind::Request,1},e);}
 else if(id=="complex"){int p[4],r[4];for(int i=0;i<4;++i){p[i]=GraphModelOps::addProcess(m,"P"+std::to_string(i+1));r[i]=GraphModelOps::addResource(m,"R"+std::to_string(i+1));}std::string e;for(int i=0;i<3;++i){GraphModelOps::addEdge(m,{p[i],r[i],EdgeKind::Allocation,1},e);GraphModelOps::addEdge(m,{p[i],r[(i+1)%3],EdgeKind::Request,1},e);}GraphModelOps::addEdge(m,{p[3],r[3],EdgeKind::Allocation,1},e);}
 else if(id=="contention"){int p1=GraphModelOps::addProcess(m,"P1"),p2=GraphModelOps::addProcess(m,"P2"),p3=GraphModelOps::addProcess(m,"P3");int r1=GraphModelOps::addResource(m,"R1",2),r2=GraphModelOps::addResource(m,"R2",2);std::string e;GraphModelOps::addEdge(m,{p1,r1,EdgeKind::Allocation,1},e);GraphModelOps::addEdge(m,{p2,r2,EdgeKind::Allocation,1},e);GraphModelOps::addEdge(m,{p3,r1,EdgeKind::Request,1},e);GraphModelOps::addEdge(m,{p1,r2,EdgeKind::Request,1},e);}
 else throw std::invalid_argument("Unknown scenario id: "+id);
 return m;}
}

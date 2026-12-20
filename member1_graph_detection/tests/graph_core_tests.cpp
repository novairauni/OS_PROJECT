#include "deadlock_detector.h"
#include "graph_json.h"
#include "incident_recorder.h"
#include "graph_validator.h"
#include "scenario_library.h"
#include <cassert>
#include <QCoreApplication>
#include <QJsonArray>
#include <QTemporaryDir>
#include <iostream>

using namespace ds::graph;
using ds::EdgeKind;
static void testNoDeadlock(){auto m=ScenarioLibrary::create("no_deadlock");auto v=GraphValidator::validate(m);assert(v.valid);auto r=DeadlockDetector::detectSingleInstanceCycles(m);assert(!r.deadlockDetected);}
static void testTwoProcessCycle(){auto m=ScenarioLibrary::create("two_process");auto r=DeadlockDetector::detectSingleInstanceCycles(m);assert(r.deadlockDetected);assert(r.processIds.size()==2);assert(r.resourceIds.size()==2);assert(r.cycleNodeKeys.size()>=4);}
static void testThreeProcessCycle(){auto m=ScenarioLibrary::create("three_process");auto r=DeadlockDetector::detectSingleInstanceCycles(m);assert(r.deadlockDetected);assert(r.processIds.size()==3);}
static void testMultipleInstances(){auto m=ScenarioLibrary::create("multiple_instances");assert(!DeadlockDetector::allResourcesSingleInstance(m));auto r=DeadlockDetector::detectMultipleInstances(m);assert(!r.deadlockDetected);assert(r.finalFinish.size()==3);}
static void testContentionNoDeadlock(){auto m=ScenarioLibrary::create("contention");auto r=DeadlockDetector::detectMultipleInstances(m);assert(!r.deadlockDetected);}
static void testComplexScenario(){auto m=ScenarioLibrary::create("complex");auto r=DeadlockDetector::detectSingleInstanceCycles(m);assert(r.deadlockDetected);assert(r.processIds.size()==3);}
static void testMultipleInstanceDeadlock(){GraphModel m;int p1=GraphModelOps::addProcess(m,"P1"),p2=GraphModelOps::addProcess(m,"P2");int r1=GraphModelOps::addResource(m,"R1",2),r2=GraphModelOps::addResource(m,"R2",2);std::string error;assert(GraphModelOps::addEdge(m,{p1,r1,EdgeKind::Allocation,2},error));assert(GraphModelOps::addEdge(m,{p2,r2,EdgeKind::Allocation,2},error));assert(GraphModelOps::addEdge(m,{p1,r2,EdgeKind::Request,1},error));assert(GraphModelOps::addEdge(m,{p2,r1,EdgeKind::Request,1},error));auto r=DeadlockDetector::detectMultipleInstances(m);assert(r.deadlockDetected);assert(r.deadlockedProcessIds.size()==2);assert(r.involvedResourceIds.size()==2);}
static void testSixScenarios(){assert(ScenarioLibrary::list().size()==6);for(const auto&s:ScenarioLibrary::list()){auto m=ScenarioLibrary::create(s.id);assert(GraphValidator::validate(m).valid);}}
static void testValidation(){auto m=ScenarioLibrary::create("two_process");m.edges.push_back({m.processes.front().id,m.resources.front().id,EdgeKind::Allocation,1});auto r=GraphValidator::validate(m);assert(!r.valid);}
static void testDuplicateProcessId(){auto m=ScenarioLibrary::create("no_deadlock");m.processes[1].id=m.processes[0].id;assert(!GraphValidator::validate(m).valid);}
static void testMissingEndpoint(){auto m=ScenarioLibrary::create("no_deadlock");m.edges.push_back({999,1,EdgeKind::Request,1});assert(!GraphValidator::validate(m).valid);}
static void testInvalidQuantityAndKind(){auto m=ScenarioLibrary::create("no_deadlock");m.edges.push_back({1,1,EdgeKind::Request,0});assert(!GraphValidator::validate(m).valid);m.edges.pop_back();m.edges.push_back({1,1,static_cast<EdgeKind>(99),1});assert(!GraphValidator::validate(m).valid);}
static void testZeroAllocationFinish(){GraphModel m;GraphModelOps::addProcess(m,"P1");int p2=GraphModelOps::addProcess(m,"P2");int r=GraphModelOps::addResource(m,"R1",1);std::string error;assert(GraphModelOps::addEdge(m,{p2,r,EdgeKind::Allocation,1},error));auto result=DeadlockDetector::detectMultipleInstances(m);assert(result.initialFinish.size()==2);assert(result.initialFinish[0]);assert(!result.deadlockDetected);}
static void testIncidentRecording(){auto m=ScenarioLibrary::create("two_process");IncidentRecorder recorder;recorder.append("incident.created",m);recorder.append("detection.completed",m);assert(recorder.size()==2);assert(recorder.eventAt(1).value("event").toString()=="detection.completed");QTemporaryDir dir;assert(dir.isValid());QString error;const auto path=dir.filePath("incident.json");assert(recorder.save(path,error));IncidentRecorder loaded;assert(loaded.load(path,error));assert(loaded.size()==2);assert(loaded.eventAt(0).value("graph").toObject().value("processes").toArray().size()==2);}
static void testJsonRoundTrip(){auto m=ScenarioLibrary::create("three_process");QTemporaryDir dir;assert(dir.isValid());QString error;const auto path=dir.filePath("scenario.json");assert(saveJsonFile(m,path,error));GraphModel copy;assert(loadJsonFile(path,copy,error));assert(copy.processes.size()==m.processes.size());assert(copy.resources.size()==m.resources.size());assert(copy.edges.size()==m.edges.size());}
int main(int argc,char**argv){QCoreApplication app(argc,argv);testNoDeadlock();testTwoProcessCycle();testThreeProcessCycle();testMultipleInstances();testContentionNoDeadlock();testComplexScenario();testMultipleInstanceDeadlock();testSixScenarios();testValidation();testDuplicateProcessId();testMissingEndpoint();testInvalidQuantityAndKind();testZeroAllocationFinish();testJsonRoundTrip();testIncidentRecording();std::cout<<"All Member 1 graph-core tests passed.\n";return 0;}

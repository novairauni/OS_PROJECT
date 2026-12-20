# Member 1 acceptance checklist

| Requirement | Implementation/evidence |
|---|---|
| Process/resource graph and resource instance counts | `GraphModel`, `GraphCanvas` |
| Add/delete processes/resources | Graph panel controls and left object lists |
| Add/remove request/allocation edges | Connect dialog and edge list/delete |
| Drag nodes, zoom/reset | Movable graph items; zoom and Fit controls |
| Save/load JSON | `graph_json.*`; schema version 1 |
| Unique IDs, valid endpoints/directions, nonnegative quantities, capacity | `GraphValidator` |
| Single-instance DFS with cycle reconstruction | `DeadlockDetector::detectSingleInstanceCycles` |
| Multiple-instance matrix detection | `DeadlockDetector::detectMultipleInstances` |
| Six required scenarios | `ScenarioLibrary` |
| Execution time, visited nodes, processed edges, detected processes/cycles, memory estimate | `DetectionMetrics` and result panel |
| Qt panel and worker executable | `GraphPanel`, `graph_engine_worker` |
| fork + exec + waitpid and unnamed pipe | `GraphWorkerClient` (two unidirectional pipes) |
| Graph event FIFO and inter-module FIFOs | `FifoManager` |
| SIGUSR1 snapshot and shared SIGINT | Handler in `graph_engine_worker`; `SignalBridge` in the main application forwards SIGUSR1 to it |
| Two pthreads and non-default stack | `PosixRuntime`, running inside `graph_engine_worker`; the detection pthread has a 16 MiB stack |
| Mutex and semaphore | `PosixRuntime` and the one-shot mode of `graph_engine_worker` |
| xv6 syscall, patch and user test | `xv6/patches/member1_dlwatch.patch`, `xv6/user_tests/dlwatchtest.c` |
| Performance graph/table | `PerformancePanel`; six required sizes × both model assumptions; measured metrics |

## Deterministic tests
- No-deadlock graph.
- Two-process single-instance cycle.
- Three-process cycle.
- Multiple-instance scenario uses matrix detection.
- Contention without deadlock.
- Invalid over-capacity graph is rejected.
- JSON save/load round-trip preserves node/edge counts and positions.

Run `./scripts/run_all_tests.sh` after building.

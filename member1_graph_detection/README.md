# Member 1 — Graph Editor & Detection

## Scope implemented
- Process/resource graph model with instance counts, request/allocation edges and saved node positions.
- Structural validation: positive/unique IDs, endpoint existence, positive quantities, duplicate edges and allocation capacity.
- DFS cycle reconstruction for graphs where every resource type has exactly one instance.
- Multiple-instance matrix deadlock detection using `Available`, `Allocation`, `Request`, `Work` and `Finish`; zero-allocation processes start with `Finish=true` as required by the project specification.
- Member 1 incident contribution: record timestamped graph snapshots/detection events, replay/step through the graph timeline, restore the live graph, and import/export incident JSON.
- Six built-in scenarios: no deadlock, two-process deadlock, three-process circular wait, multiple instances, complex deadlock, contention without deadlock.
- Interactive Qt canvas: process circles, resource rectangles, directional request/allocation edges, edge quantities, drag positions, zoom, lists, add/delete/connect, save/load JSON, reset, cycle highlighting.
- Detection metrics: elapsed time, visited nodes, processed edges, detected processes/cycles and estimated memory.
- POSIX worker lifecycle: `fork` + `execv` + two unidirectional unnamed pipes + `waitpid`.
- Three graph-owned FIFOs: `/tmp/ds_graph_events.fifo`, `/tmp/ds_graph_to_banker.fifo`, `/tmp/ds_graph_to_recovery.fifo`; JSON Lines envelope; non-blocking FIFO setup/write attempts (no hang when a peer is offline); restrictive permissions; only FIFOs created by this run are unlinked.
- `SIGUSR1` snapshot/export: the main application forwards the signal to `graph_engine_worker`, whose handler requests the export; shared `SIGINT` graceful shutdown; handlers only set `sig_atomic_t` flags.
- Two concurrent pthread workers inside `graph_engine_worker`: detection and analytics; detection uses a non-default (16 MiB) stack because DFS is recursive; pthread mutex protects the shared graph snapshot/queues; POSIX semaphores control pending work.
- Member 1 xv6 `dlwatch(int enable)` patch and user test template.

## Build

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config qt6-base-dev qt6-base-dev-tools libqt6charts6-dev
./scripts/build.sh
./scripts/run_all_tests.sh
./scripts/run.sh
```

Qt Charts is required by the selected team stack and renders measured detection-time results.

Build the independent module target with `cmake --build build --target graph_module`; build its worker with `cmake --build build --target graph_engine_worker`.

## Worker protocol
The parent sends one JSON object and newline to the worker's stdin. The worker returns one JSON object and newline on stdout. The parent owns both pipes and the child PID, enforces a timeout, closes descriptors, and calls `waitpid`.

## Signals
- `kill -USR1 <deadlock_studio_pid>`: export current graph to `/tmp/deadlock_studio_graph_snapshot.json`.
- `Ctrl+C`: set shutdown flag; Qt event loop closes the app; worker threads are joined and app-created FIFOs are removed.

## Notes
- Single-instance DFS must not be used for multiple-instance resource types.
- A cycle is not sufficient proof of deadlock in a multiple-instance resource model; the matrix detector is selected instead.
- Simulated graph entities are never host OS processes. Recovery must never kill arbitrary host processes.
- The Banker's and Recovery tabs are explicit integration placeholders owned by Members 2 and 3; this Member 1 package does not impersonate their implementations.


## Recovery integration
The Graph panel also publishes `graph.snapshot` updates to `/tmp/ds_graph_to_recovery.fifo` so Recovery can invalidate stale incident evidence, and listens for `recovery.graph.refresh` on `/tmp/ds_recovery_to_graph.fifo`. It validates the received graph JSON, applies the post-recovery process/resource edges, updates the canvas and publishes the resulting graph snapshot through the existing Banker integration path.

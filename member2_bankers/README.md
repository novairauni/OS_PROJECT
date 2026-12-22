# Member 2 — Banker's Avoidance

Owner: Saba Hussain (Member 2). This implementation is integrated into the existing Deadlock Studio Qt 6 application and uses the shared `ds::ResourceSnapshot` data model as its authoritative state type.

## Scope
- Editable process allocation and maximum-claim vectors; dynamically add/remove processes and resource types.
- Total vector is editable; Available is calculated automatically as Total minus the sum of allocations. Need is calculated as Max - Allocation.
- Strict validation: positive unique IDs, matrix dimensions, non-negative values, Allocation <= Max, Need consistency, Available <= Total and Allocation + Available = Total.
- Banker's Safety Algorithm: Work/Finish iteration, selected process, Need, Allocation, Work before/after, safe sequence and unfinished process list.
- Banker's Resource Request Algorithm: process/vector validation, Request <= Need, Request <= Available, tentative allocation, safety check, commit on safe result, exact rollback on unsafe result and version increments only on committed state changes.
- Clear distinction: an unsafe Banker state is not automatically an existing deadlock.
- Qt panel: state tables, live Need calculation, request form, result/rollback explanation, trace, status, and measured performance charts.
- Six synthetic workload sizes from the team specification; five measured repetitions per workload. Four measured charts show processes/time, resources/time, grants/denials and safety checks/workload. The UI does not ship fabricated benchmark values.
- Banker incident history contribution: records allocation snapshots, safety outcomes, request decisions, graph imports and accepted recovery commits with sequence, timestamp, version and details. Supports pause/resume recording, JSON export/import, step backward/forward and read-only replay that never overwrites live state.
- Worker process: `fork()` + `execv()` + two unidirectional unnamed pipes + timeout + `waitpid()`; JSON Lines input/output.
- Worker creates two concurrent pthreads (safety and request processing); the request thread uses a non-default stack size. A pthread mutex protects shared state and POSIX semaphores gate the two pending-job queues.
- `SIGUSR2` sets a signal-safe flag in the desktop process; a Qt timer consumes it and requests a safety recalculation. The worker also has a minimal SIGUSR2 handler. `SIGINT` is handled as a shutdown flag in the worker; the shared app's SIGINT lifecycle is owned by the main application.
- `/tmp/ds_graph_to_banker.fifo` is consumed by the Banker panel. Graph process/resource IDs, capacities, allocation edges and request edges become the Banker snapshot. Existing Max claims are preserved by matching IDs; new pairs start with Max = Allocation + current Request and the UI explicitly asks the user to review these initial claims.
- `/tmp/ds_banker_events.fifo` publishes safety/request events and is consumed by the Banker panel's non-blocking reader thread. `/tmp/ds_banker_to_recovery.fifo` publishes authoritative snapshots for Member 3 when a reader is present. `/tmp/ds_recovery_to_banker.fifo` is opened by the Banker panel for version-checked `recovery.commit` messages; stale or invalid updates are rejected. If a peer is offline, the worker returns an explicit IPC warning rather than blocking or silently pretending delivery succeeded. Restrictive permissions and FIFO type/owner checks are used; only FIFOs created by the module are removed.
- xv6 syscall `setprocclaim(int max_children)` patch and `procclaimtest.c`.

## Build

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config qt6-base-dev qt6-base-dev-tools libqt6charts6-dev
./scripts/build.sh
./scripts/run_all_tests.sh
./scripts/run.sh
```

Build only Member 2:

```bash
cmake --build build --target banker_module banker_engine_worker banker_engine_tests
./build/banker_engine_tests
```

## Worker JSON contract

Request example (fields use the shared `ResourceSnapshot` naming convention):

```json
{
  "operation": "safety",
  "state": {
    "process_ids": [1], "resource_ids": [1],
    "total": [1], "available": [1],
    "allocation": [[0]], "maximum": [[1]],
    "need": [[1]], "request": [[0]], "version": 1
  }
}
```

`operation` is `safety` or `request`. A request also carries `process_id` and `request` vector. The worker returns a JSON object with `ok`, `operation`, and `result`; request operations also return the committed/current `state`.

## Integration contract
- Member 2 is authoritative for committed `Available`, `Allocation`, `Max`, `Need`, `Request` and snapshot version.
- Graph topology/layout stays Member 1-owned. Graph-to-Banker coordination is through the agreed JSON Lines FIFO, not by including Member 1 `.cpp` files.
- Banker publishes `banker.safety.result`, `banker.request.result` and `banker.snapshot` envelopes. The full snapshot is sent to `/tmp/ds_banker_to_recovery.fifo` for Member 3.
- Recovery sends a `recovery.commit` envelope with `expected_version`, `recovery_id` and a complete new `state` to `/tmp/ds_recovery_to_banker.fifo`. Member 2 validates the old version, requires new version = old + 1, revalidates all invariants and only then replaces its authoritative state. Member 2 does not implement Member 3's victim selection or recovery execution.

## Important limitations
- The Qt desktop application has not been compiled in this build environment because Qt 6 development packages are not installed here. Run the documented CMake build on Ubuntu VMware before merging.
- The pure C++ Banker engine tests are compiled and run independently in this environment.
- xv6 patch application/QEMU execution must be verified against the exact team-pinned xv6 commit. See `xv6/README_MEMBER2.md`.

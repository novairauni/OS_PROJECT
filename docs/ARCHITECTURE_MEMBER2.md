# Member 2 architecture — Banker's Avoidance

```text
Qt Banker Panel
  | editable shared ResourceSnapshot + request form
  v
BankerWorkerClient (GUI-side QThread)
  | parent process: fork / execv / waitpid
  | unnamed pipe: JSON request -> worker stdin
  | unnamed pipe: JSON result <- worker stdout
  v
banker_engine_worker
  | safety pthread + request pthread
  | POSIX semaphores: independent pending-job gates
  | pthread mutex: authoritative worker snapshot
  | SIGUSR2: signal-safe recalculate flag
  | JSON Lines event publication
  +--> /tmp/ds_banker_events.fifo (GUI reader)
  +--> /tmp/ds_banker_to_recovery.fifo (Member 3 reader)
  <--- /tmp/ds_recovery_to_banker.fifo (version-checked commit reader)
  +-- BankerHistoryRecorder (snapshot/result timeline, JSON export/load, read-only step replay)

Pure engine (no QWidget dependency)
  +-- validate invariants
  +-- Banker's Safety Algorithm
  +-- Banker's Resource Request Algorithm
```

## State ownership
`ds::ResourceSnapshot` in `shared/include/common_types.h` is the common state structure. Member 2 owns committed resource matrices and snapshot version. The GUI edits a local draft; validation occurs before dispatch. The worker receives a JSON copy and returns the committed state. The desktop UI thread only updates widgets from queued Qt invocations.

## Algorithm contracts
- Safety: `Work = Available`; all `Finish=false`; repeatedly choose unfinished `i` with `Need[i] <= Work`; then `Work += Allocation[i]`, mark Finish and append `Pi`.
- Request: reject invalid process/vector/negative values, `Request > Need`, or `Request > Available`; tentatively update Available/Allocation/Need; run safety; commit and increment version if safe; otherwise restore exact pre-request vectors and keep version unchanged.

## Complexity
For `n` processes and `m` resource types, the safety algorithm scans up to `n` processes per successful completion: `O(n²m)` worst case, with `O(n+m)` auxiliary space excluding input matrices and trace. The request algorithm adds `O(m)` validation/update work plus one safety run, so `O(n²m)` worst case. Trace storage is `O(nm)`.

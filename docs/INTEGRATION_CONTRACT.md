# Deadlock Studio integration contract

## Shared state authority
- Member 1 owns graph topology, node layout and graph detection evidence.
- Member 2 owns the authoritative committed `ds::ResourceSnapshot`: process/resource IDs, Total, Available, Allocation, Max, Need, Request and version.
- Member 3 owns recovery policy/history and proposes state changes through a version-checked coordinator; it must not mutate a competing copy.

## Named FIFO paths
- `/tmp/ds_graph_events.fifo` — Member 1 graph events/status.
- `/tmp/ds_graph_to_banker.fifo` — graph snapshot and allocation/request edge evidence; Member 2 reads this FIFO and derives resource totals, allocation and outstanding request matrices. Max claims are preserved for matching IDs or explicitly initialized as Allocation + Request for new pairs.
- `/tmp/ds_graph_to_recovery.fifo` — deadlock report and cycle evidence.
- `/tmp/ds_banker_events.fifo` — Member 2 safety/request/status events; Member 2 panel reads this FIFO.
- `/tmp/ds_banker_to_recovery.fifo` — Member 2 authoritative snapshot for Member 3.
- `/tmp/ds_recovery_to_banker.fifo` — Member 2 reads version-checked recovery commits from Member 3. The `recovery.commit` payload must contain `expected_version`, `recovery_id` and a complete validated `state`; Member 2 accepts only when expected version equals its current version and new state version is exactly current + 1.

All FIFO messages are JSON Lines: one UTF-8 JSON object plus newline. Never send raw C++ object memory. Readers must handle partial reads, multiple lines per read, oversized/malformed messages, EOF, EINTR and missing peers. Validate FIFO type and owner; use restrictive permissions; unlink only paths created by the current process/session.

## Envelope

```json
{
  "protocol_version": 1,
  "message_id": "unique-id",
  "incident_id": "incident-id",
  "sequence": 1,
  "timestamp_utc": "ISO-8601",
  "source": "banker",
  "target": "recovery",
  "event": "banker.snapshot",
  "snapshot_version": 1,
  "payload": {}
}
```

## Recovery-to-Banker commit contract

```json
{
  "protocol_version": 1,
  "message_id": "recovery-commit-unique-id",
  "incident_id": "incident-id",
  "sequence": 8,
  "timestamp_utc": "ISO-8601",
  "source": "recovery",
  "target": "banker",
  "event": "recovery.commit",
  "snapshot_version": 4,
  "payload": {
    "recovery_id": "recovery-id",
    "expected_version": 4,
    "state": { "process_ids": [], "resource_ids": [], "total": [], "available": [], "allocation": [], "maximum": [], "need": [], "request": [], "version": 5 }
  }
}
```

The state above is schematic only; all arrays must match the actual resource/process dimensions and pass the Banker invariants. A stale expected version or invalid snapshot is rejected and logged.

## Member 2 event names
- `banker.safety.result`: safe flag, explanation, safe sequence, unfinished processes, Work/Finish trace and measured metrics.
- `banker.request.result`: grant/deny reason, rollback flag, before/after versions and vectors.
- `banker.snapshot`: complete shared `ResourceSnapshot` payload, plus `priorities` (`[{process_id, priority}]`) and `preemptible_flags` (`[{resource_id, preemptible, release_weight}]`) taken from the graph. Recovery uses them as its starting values; both fields may be missing.

## Edge and algorithm semantics
- Request edge: Process → Resource.
- Allocation edge: Resource → Process.
- Banker's unsafe state does not automatically mean the current graph is deadlocked.
- Member 2 increments the snapshot version only after a committed resource request. Rejected requests preserve exact matrices and version.

## Syscall allocation for shared xv6-riscv branch
- Existing `sync`: 22
- Member 1 `dlwatch`: 23
- Member 2 `setprocclaim`: 24
- Member 3 `recoverproc`: 25

Pin one exact xv6-riscv commit and apply/review all patches against that same tree.


## Recovery commit acknowledgement and graph refresh
- Member 2 publishes `recovery.commit.accepted` or `recovery.commit.rejected` to `/tmp/ds_recovery_events.fifo` after validating a `recovery.commit` request. The acknowledgement includes the matching `recovery_id` and the current authoritative version.
- Member 3 must wait for the matching acceptance before publishing a graph refresh. A rejected/stale commit must not mutate the graph.
- After acceptance, Member 3 publishes `recovery.graph.refresh` to `/tmp/ds_recovery_to_graph.fifo` with the updated graph JSON and recovery report. Member 1 validates and applies the graph snapshot, then publishes the resulting graph snapshot through the existing graph-to-Banker path.
- `recovery.commit.proposed`, `recovery.commit.accepted`, `recovery.commit.rejected`, `recovery.completed` and `recovery.graph.refresh` are JSON Lines events; every envelope carries a unique message ID, incident ID, sequence and timestamp.

## Snapshot/report correlation
Banker `banker.snapshot` payloads include `source_graph_model_version`, identifying the graph model version from which the matrices were imported. Recovery must pair `deadlock.detected` evidence with a Banker snapshot carrying the same graph model version. A mismatched pair is not eligible for scoring or execution; the UI waits for the matching Banker snapshot. After recovery is accepted, the refreshed graph version is re-imported by Banker and republished with its new source graph version.

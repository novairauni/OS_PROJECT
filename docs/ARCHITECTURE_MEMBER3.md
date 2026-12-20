# Member 3 architecture — Recovery Manager

## Data flow

```text
Member 1 Graph Editor
  graph.snapshot invalidates stale Recovery incidents
  deadlock.detected + graph snapshot
       │ /tmp/ds_graph_to_recovery.fifo
       ▼
Member 3 Recovery Manager ◄──── banker.snapshot + authoritative matrices
       │                                  ▲
       │ victim comparison                │ /tmp/ds_banker_to_recovery.fifo
       │ termination / eligible preemption│
       ▼                                  │
recovery_engine_worker                    │
  fork/exec + unnamed pipes               │
  selection pthread + execution pthread   │
  mutex + semaphores + SIGALRM/SIGINT      │
       │                                  │
       ├── /tmp/ds_recovery_events.fifo    │
       │                                  │
       └── recovery.commit ────────────────┘
              /tmp/ds_recovery_to_banker.fifo
                         │
                 Banker validates version
                         │
            recovery.commit.accepted/rejected
                 /tmp/ds_recovery_events.fifo
                         │
             if accepted only: graph refresh
                         ▼
            /tmp/ds_recovery_to_graph.fifo
                         │
                Member 1 applies graph JSON
```

## Authority boundary

- Banker is the only owner of committed `Available`, `Allocation`, `Max`, `Need`, `Request` and `version`. Banker snapshots carry `source_graph_model_version`; Recovery pairs a deadlock report with a snapshot only when both graph model versions match, and refuses to score a mismatched/stale pair.
- Recovery uses a validated copy for scoring and a tentative transaction result. It cannot mutate Banker state directly.
- Banker accepts a commit only when `expected_version == current.version`, the complete state passes the existing Banker invariants, and `new.version == current.version + 1`. Banker sends `recovery.commit.accepted` or `recovery.commit.rejected` to the recovery event FIFO with the matching recovery ID.
- The graph refresh is delayed until the matching commit acknowledgement is received. A stale or invalid commit cannot cause the graph to be refreshed from a rejected local result.

## Worker request

One JSON object per request. `operation` is `select` or `execute`; `input` contains the shared snapshot, deadlock report, process profiles, resource metadata, configurable weights and restart policy. Execute requests also contain selected victim IDs, action and a unique recovery ID. Worker output contains both strategy scores and, for execution, the complete updated state and verification result.

## Error handling

Invalid matrices/profiles/weights, stale deadlock reports, unknown victims, non-preemptible-only recovery, malformed JSON, oversized messages, missing FIFO peers, stale Banker commits, worker timeout and cancellation are reported as explicit errors. A failed transaction leaves the original snapshot and version unchanged.

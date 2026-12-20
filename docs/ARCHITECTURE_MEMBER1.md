# Member 1 architecture

```text
Qt Main Window
  ├── Dashboard
  ├── Graph Editor & Detection (Member 1)
  │     ├── GraphCanvas / GraphPanel
  │     ├── GraphModel + GraphValidator
  │     ├── DeadlockDetector (DFS or multiple-instance matrix)
  │     ├── GraphWorkerClient: one-shot graph_engine_worker for the Detect button (fork/exec, two pipes)
  │     ├── GraphServiceClient: long-lived graph_engine_worker --service (fork/exec, two pipes, SIGUSR1)
  │     │     └── inside the worker: PosixRuntime, detection pthread (16 MiB stack) + analytics pthread
  │     └── FIFO publisher: graph events + graph-to-Banker + graph-to-Recovery
  ├── Banker's Avoidance (Member 2 integrated)
  ├── Recovery Manager (Member 3 integrated)
  ├── Incident Simulator (group feature: one worker process group per incident)
  └── Performance Center (measured Member 1 workloads)

Separate teaching-kernel lab: xv6-riscv + QEMU + dlwatchtest
```

## Ownership and state
Member 1 owns graph topology and node layout. Member 2 owns authoritative allocation matrices. Member 1 publishes graph/detection evidence; it must not create a competing authoritative Banker snapshot. Recovery actions update the graph only after Member 3/Member 2 publish a committed state update.

## IPC envelope
One JSON object per line. Envelope fields: `protocol_version`, `message_id`, `timestamp_utc`, `source`, `target`, `event`, `snapshot_version`, `payload`. No raw C++ object bytes cross a process boundary.

## Safety rules
Signal handlers only set `volatile sig_atomic_t` flags. UI updates occur on the Qt thread. Simulated process recovery never sends signals to host processes. FIFO cleanup only unlinks FIFOs created by this process run.

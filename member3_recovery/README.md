# Member 3 — Recovery Manager

**Owner:** Member 3  
**Project:** Deadlock Studio • CS-325L • G4  
**Implementation:** C++17, Qt 6 Widgets, Qt Core JSON, Linux/POSIX

## Purpose and ownership

Recovery Manager consumes Member 1's confirmed deadlock evidence and Member 2's authoritative `ResourceSnapshot`. It owns victim-selection policy, recovery history and recovery execution requests. It does **not** own a second authoritative resource state: it proposes a complete new snapshot to Banker, which validates and commits it only when `expected_version` matches the current version and the new version is exactly `current + 1`.

All recovery operations are simulated. The desktop application never sends `kill()` to arbitrary host processes. The only child process it manages is its own `recovery_engine_worker` experiment worker, and cancellation targets that worker's process group.

## Functional features

1. Receive `graph.snapshot` updates (to invalidate stale incident reports) and `deadlock.detected` from `/tmp/ds_graph_to_recovery.fifo`, plus the authoritative `banker.snapshot` from `/tmp/ds_banker_to_recovery.fifo`. Snapshots carry the source graph model version; the module refuses to score evidence until the report and Banker snapshot refer to the same graph version.
2. Display affected process IDs, process profiles, resource holdings, outstanding requests, resource preemptibility and release weights.
3. Edit the five documented victim-scoring inputs: priority, completed work, allocated-resource amount, restart cost and process importance. Five non-negative weights are configurable in the panel; defaults are 0.20 each.
4. Compare **Minimum Recovery Cost** and **Maximum Resource Release per Cost** on the same snapshot.
5. Select the recommended victim or manually override it; multiple victims may be selected.
6. Execute simulated termination or eligible-resource preemption.
7. Reject preemption of resources not explicitly marked preemptible. A preemption request that cannot reclaim any resource is rejected without changing the snapshot.
8. Apply the selected restart policy. `completedWork` represents work since the last checkpoint; “Restart from checkpoint” resets that value to zero for preempted processes, while “Preserve progress” retains it.
9. Revalidate the updated matrices and rerun multiple-instance detection against the original deadlocked process set. The UI reports resolved or unresolved and permits another recovery round.
10. Send a version-checked `recovery.commit` to Banker. The graph is refreshed only after an explicit `recovery.commit.accepted` acknowledgement. A stale/invalid commit produces `recovery.commit.rejected`; no graph mutation is sent.
11. Record comparison and execution events, display committed recovery history, export/import the complete JSON event history, and replay it read-only one event at a time.
12. Cancel the worker process group from the panel or through its timeout path; reap the worker with `waitpid`.

## Scoring rules

The minimum-cost score is a project heuristic, not a universal operating-system formula. Each input is normalized against the largest corresponding value among the current process profiles. Larger priority, completed work, allocated-resource burden, restart cost and importance all increase the estimated cost of aborting that process:

`MinimumCost = (wP·priorityNorm + wW·workNorm + wA·allocatedNorm + wR·restartNorm + wI·importanceNorm) / (wP+wW+wA+wR+wI)`

The candidate with the smallest score wins; exact ties choose the lower process ID.

For maximum release efficiency:

`RecoveryEfficiency = WeightedResourcesReleased / RecoveryCost`

`WeightedResourcesReleased` is the sum of each reclaimable instance multiplied by that resource's configured `releaseWeight`. For termination all held instances are reclaimable; for preemption only `preemptible=true` holdings contribute. The allocated-resource term in the minimum-cost score follows the same selected action. The implementation uses the normalized minimum-cost score as `RecoveryCost`. If cost is zero and positive resources are released, efficiency is positive infinity; if both cost and release are zero, efficiency is zero. Exact efficiency ties choose lower recovery cost, then lower process ID. The UI renders infinity as `∞`.

The two algorithms intentionally remain separate: minimum cost can recommend a different victim from maximum release efficiency. Both scores are visible before the user executes recovery.

## Recovery semantics

### Simulated termination

- Selected victims must appear in the current deadlock report.
- Set their allocation rows to zero, add the released quantities to `Available`, clear outstanding requests and set `Need = Max`.
- Record the selected process IDs as simulated `ABORTED` in the recovery report/history. The graph node is retained and labelled `[ABORTED]`; its active edges are removed.
- The Banker state version advances exactly once for the committed transaction.

### Eligible-resource preemption

- Only resources with `preemptible=true` may be reclaimed.
- Non-preemptible holdings remain allocated and are reported as blocked from reclamation.
- The process remains in the simulated process set. “Restart from checkpoint” resets work completed since the last checkpoint; “Preserve progress” retains it.
- If no eligible resource is reclaimed, the transaction fails without a version increment.

### Verification

The post-recovery matrix detector uses `Available`, `Allocation`, and `Request` (`Work` and `Finish` internally). It considers only processes in the original deadlock report when reporting remaining deadlocked participants. An unsafe Banker state is not described as proof of a deadlock.

## POSIX implementation

- `RecoveryWorkerClient`: `fork()` + `execv()` + `waitpid()`; unnamed pipes carry one bounded JSON Lines request and response.
- Worker process group: `setpgid()`; cancellation/timeout sends a signal to the worker process group, not to simulated process IDs.
- `/tmp/ds_recovery_events.fifo`: recovery comparison, completion and commit-proposal events.
- `/tmp/ds_recovery_to_banker.fifo`: version-checked commit request.
- `/tmp/ds_recovery_to_graph.fifo`: post-commit graph refresh, emitted only after Banker acknowledgement.
- `/tmp/ds_graph_to_recovery.fifo`: incoming Member 1 deadlock evidence.
- `/tmp/ds_banker_to_recovery.fifo`: incoming Member 2 authoritative snapshot.
- Worker uses two concurrent pthread roles (victim selection and recovery execution), a pthread mutex for the shared recovery context/history, POSIX semaphores for job dispatch, a non-default stack size for the execution thread, `SIGALRM` for the bounded checkpoint/timeout and `SIGINT` for shutdown.
- Every FIFO uses JSON Lines, restrictive permissions and owner/type checks. No raw C++ object memory is sent.

## Build targets

```bash
cmake --build build --target member3_recovery
cmake --build build --target recovery_engine_tests
```

The independent algorithm test can also be run without Qt:

```bash
./scripts/test_recovery_core.sh
```

Full application build and run:

```bash
./scripts/build.sh
./scripts/run_all_tests.sh
./scripts/run.sh
```

## Acceptance tests

`recovery_engine_tests` covers valid/stale input, minimum-cost selection, one-victim termination, multi-victim termination, preemption of a preemptible resource, rejection when only non-preemptible resources are held, version increments and invalid victim rejection. The Qt integration workflow additionally requires a full Ubuntu/Qt run to verify Graph → Banker → Recovery → Banker acknowledgement → Graph refresh, worker cancellation, event history export and the dashboard.

## xv6 contribution

See `../xv6/README_MEMBER3.md`, `../xv6/patches/member3_recoverproc.patch` and `../xv6/user_tests/recovertest.c`. Syscall number 25 is reserved by the team integration contract. The patch must be reviewed and tested against the team's exact pinned xv6-riscv commit before use.

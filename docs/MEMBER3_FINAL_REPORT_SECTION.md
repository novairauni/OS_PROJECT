# Member 3 contribution — Recovery Manager

## Objective

Member 3 implemented the Recovery Manager for Deadlock Studio. The module consumes Member 1's deadlock evidence and Member 2's authoritative resource snapshot, recommends recovery victims, applies a simulated termination or eligible-resource preemption transaction, and verifies the resulting resource state. It does not terminate arbitrary Ubuntu host processes.

## Design and algorithms

### Minimum Recovery Cost

For every process in the current deadlock report, the selector normalizes five process attributes against the largest corresponding profile value: priority, completed work, allocated resources that are reclaimable by the selected action, restart cost and process importance. It computes a configurable weighted average. The lowest score is recommended; exact ties use the lower process ID.

### Maximum Resource Release per Cost

The selector computes weighted reclaimable resources as the sum of allocated instances multiplied by each resource's configured release weight. It divides this by the normalized recovery-cost score. A positive release with zero cost is treated as infinite efficiency; zero release and zero cost is treated as zero efficiency. Ties use lower recovery cost and then lower process ID. During preemption scoring, non-preemptible holdings are excluded from reclaimable resources.

### Termination

For each selected simulated victim, the engine releases every allocated resource into Available, clears outstanding requests, sets Need to Max, records the process as aborted and increments the snapshot version once. The graph node remains visible with an `[ABORTED]` label; active request/allocation edges are removed after Banker accepts the transaction.

### Preemption

Only resources explicitly marked preemptible are reclaimed. Non-preemptible allocations remain held and are included in the explanation. If no allocation can be reclaimed, the operation is rejected without changing the snapshot version. The selected restart policy either resets completed work since the last checkpoint to zero or preserves it.

### Verification

After a candidate transaction, the engine validates the complete Banker state and reruns matrix deadlock detection using Available, Allocation and Request. It returns all unfinished processes, prioritizing those from the original report. If the state remains blocked, the user can select another victim and repeat recovery using the newly committed version.

## Integration and safety

- The recovery worker is launched with `fork()`/`execv()` and reaped with `waitpid()`; unnamed pipes carry bounded JSON Lines requests and responses.
- The worker runs victim-selection and recovery-execution pthread roles, uses a pthread mutex for shared recovery state/history, POSIX semaphores for dispatch, a non-default execution-thread stack size, `SIGALRM` for timeout/checkpoint and `SIGINT`/`SIGTERM` shutdown handling.
- Recovery status/history is published through `/tmp/ds_recovery_events.fifo`.
- Commits are sent through `/tmp/ds_recovery_to_banker.fifo` with `recovery_id`, `expected_version` and the complete proposed state.
- Banker sends a matching `recovery.commit.accepted` or `recovery.commit.rejected` acknowledgement. The graph refresh is sent through `/tmp/ds_recovery_to_graph.fifo` only after acceptance, preventing stale local results from changing the graph.
- Worker cancellation targets only the Recovery worker's own process group; the child is reaped and remaining group members are checked.
- Recovery history can be exported as JSON and replayed read-only, one event at a time. Replay never mutates the live Banker snapshot.

## Complexity

Let `P` be process count, `R` resource-type count, `D` the number of reported deadlocked processes, and `V` the number of selected victims.

- Victim scoring: `O(P·R + D·R)` time to calculate normalization and candidate scores; `O(D·R)` storage for candidate resource-release details.
- Recovery transaction: `O(V·R)` to update selected rows and resources.
- Post-recovery matrix detection: `O(P²·R)` worst-case time for repeated process scans and `O(P·R)` matrix/work storage.
- Recovery state storage: `O(P·R + D·R)` including matrices and candidate score details.

## Verification performed in the preparation environment

- `./scripts/test_recovery_core.sh` passed with `-Wall -Wextra -Wpedantic -Werror`.
- AddressSanitizer and UndefinedBehaviorSanitizer run of the recovery core tests passed.
- Test cases cover input invariants, stale versions, both victim strategies, one and multiple victims, termination, eligible preemption, non-preemptible rejection, restart/preserve policy and unchanged version on rejected operations.
- `git apply --stat xv6/patches/member3_recoverproc.patch` parsed the coordinated patch and reported nine files changed.

## Target-environment evidence still required

The preparation environment does not contain Qt 6 development packages or the team's xv6-riscv source/QEMU toolchain. The team must build and launch the complete application inside Ubuntu VMware, verify the full Graph → Banker → Recovery → Banker acknowledgement → Graph refresh flow, test worker cancellation and JSON history replay/export, and apply/build/boot the combined xv6 patches on the team's pinned commit. Do not fabricate screenshots or claim those checks have passed until performed.

## Suggested screenshots for the final submission

1. Recovery Manager with the incoming deadlock report, affected processes, held resources and requests.
2. Side-by-side victim score comparison and configured weights.
3. Manual victim override and preemption eligibility settings.
4. Successful termination and post-recovery verification.
5. Rejected non-preemptible preemption or stale commit.
6. Recovery history analytics and step-by-step read-only replay.
7. System Activity showing worker PID, FIFO acknowledgement and graceful cleanup.
8. xv6 QEMU shell showing `recovertest` PASS on the pinned kernel commit.

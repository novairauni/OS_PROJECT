# Member 3 acceptance checklist

## Core algorithm tests
- [x] Valid deadlock snapshot and matching profiles accepted.
- [x] Stale report version rejected.
- [x] Minimum Recovery Cost scores all reported candidates.
- [x] Maximum Resource Release per Cost scores the same snapshot.
- [x] Single-victim termination releases every allocation and clears requests.
- [x] Multi-victim termination releases allocations for all selected victims.
- [x] Preemption reclaims only `preemptible=true` resource instances.
- [x] Preemption with no reclaimable allocation is rejected without version change.
- [x] Banker invariants are revalidated before a result is marked successful.
- [x] Recovery version increments once per committed transaction.
- [x] Unknown/non-deadlocked/duplicate victim IDs are rejected.

## Qt/POSIX integration — must be run on Ubuntu with Qt 6
- [ ] Full CMake configure and build.
- [ ] Recovery panel opens in the integrated application.
- [ ] Graph deadlock evidence arrives over `ds_graph_to_recovery.fifo`.
- [ ] Banker authoritative snapshot arrives over `ds_banker_to_recovery.fifo`.
- [ ] Worker process is launched through fork/exec, communicates over pipes and is reaped.
- [ ] Two pthread roles, semaphore dispatch, mutex-protected shared context and non-default stack are observed.
- [ ] Recovery event FIFO records status/history events.
- [ ] Banker accepts matching-version commit and acknowledges it.
- [ ] Banker rejects stale/invalid commit and graph remains unchanged.
- [ ] Graph refresh occurs only after accepted commit.
- [ ] Worker cancellation terminates the worker process group and reaps the child.
- [ ] History export opens as valid JSON.
- [ ] Imported recovery history can be replayed one event at a time and returned to live view without changing the authoritative state.
- [ ] Worker cancellation evidence reports PID, process group, elapsed time, child reaped and remaining group members.

## xv6/QEMU — must be run against the pinned team commit
- [ ] `git apply --check` succeeds for the coordinated patch set.
- [ ] `make clean && make qemu` succeeds.
- [ ] `recovertest` prints PASS.
- [ ] Screenshot and pinned commit hash are added to the final report.

## Environment limitation
The preparation environment used to produce this package does not include Qt 6 development packages or the team's xv6-riscv source tree/QEMU toolchain. Pure C++ recovery tests are run and pass; the full Qt desktop and xv6/QEMU checks above are intentionally left unchecked rather than claimed as successful.

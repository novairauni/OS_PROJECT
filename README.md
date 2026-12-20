# Deadlock Studio — integrated three-member build

**Course:** CS-325L Operating Systems Lab • **Group:** G4 • **Stack:** C++17, Ubuntu, Qt 6 Widgets/Charts, CMake, Linux/POSIX, xv6-riscv/QEMU.

This package integrates Member 1 Graph Editor & Detection, Member 2 Banker's Avoidance and Member 3 Recovery Manager in one Qt desktop application. Member 3 includes both victim strategies, configurable weights, manual overrides, simulated termination/preemption, restart policy, post-recovery verification, worker process/IPC, FIFO acknowledgement, graph refresh, history import/export and step replay, a local-only deadlock demo, and an xv6 `recoverproc(int pid)` patch/test.

## Build and run in Ubuntu VMware

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config qt6-base-dev qt6-base-dev-tools libqt6charts6-dev
cd ~/Projects/Deadlock-Studio
./scripts/build.sh
./scripts/run_all_tests.sh
./scripts/run.sh
```

## Pure C++ algorithm tests without Qt

```bash
./scripts/test_banker_core.sh
./scripts/test_recovery_core.sh
```

## Targets

```bash
cmake --build build --target member1_graph_detection
cmake --build build --target member2_bankers
cmake --build build --target member3_recovery
cmake --build build --target recovery_engine_tests
```

## Ownership
- `member1_graph_detection/`: Member 1 graph editor, DFS/matrix deadlock detection, POSIX worker and `dlwatch` patch.
- `member2_bankers/`: Member 2 state validation, Banker safety/request algorithms, Qt panel, worker, performance charts, tests and POSIX runtime.
- `member3_recovery/`: Member 3 victim selection, recovery transaction engine, Qt panel, POSIX worker, FIFO integration, tests and xv6 contribution.
- `incident_simulator/`: group feature, the Incident Replay & Smart Recovery Simulator; see `incident_simulator/README.md`.
- `shared/`: agreed common state and JSON Lines protocol.
- `xv6/patches/`: separate per-member patches; use `./scripts/apply_member3_xv6.sh /path/to/xv6-riscv` for the Member 3 patch/test; syscall numbers coordinated as sync=22, dlwatch=23, setprocclaim=24, recoverproc=25.

## Experiments
- `experiments/member3/README.md`: deadlocked processes against victim-selection time, for both strategies.
- `experiments/team/README.md`: number of workers against cancellation and cleanup time.

## Status
Member 2 and Member 3 pure C++ engines compile with `-Werror` and their tests pass in the preparation environment. Qt 6 development packages are not installed in that environment, so the full desktop CMake build/UI and FIFO workflow have not been verified here. The Member 3 xv6 patch is a coordinated patch draft and must be applied/tested against the team's pinned xv6-riscv commit. Do not claim QEMU success until run on that source.

See `member1_graph_detection/README.md`, `member2_bankers/README.md`, `member3_recovery/README.md`, `docs/INTEGRATION_CONTRACT.md`, `docs/ARCHITECTURE_MEMBER2.md`, `docs/ARCHITECTURE_MEMBER3.md`, and `xv6/README_MEMBER3.md`.

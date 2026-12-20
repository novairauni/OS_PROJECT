# Preparation-environment verification record

## Verified here
- `./scripts/test_banker_core.sh` — passed with `g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror`.
- Banker core test cases — passed, including safe sequence, accepted request, Request > Need rejection, Request > Available rejection, invalid process/dimension/negative request, unsafe tentative request rollback, zero-allocation/zero-Need process and state invariant violations.
- `./scripts/test_recovery_core.sh` — passed with `-Werror`; recovery tests cover validation, stale versions, both victim strategies, one/multiple-victim termination, eligible preemption, non-preemptible rejection, restart policies and version preservation.
- AddressSanitizer + UndefinedBehaviorSanitizer build of the pure recovery engine tests — passed.
- `git apply --stat xv6/patches/member3_recoverproc.patch` — patch syntax parsed and reported the expected 9-file/51-insertion change set.
- CMake configure and actual CMake builds of `recovery_engine_tests` and `banker_engine_tests` passed using a temporary stub Qt package. This validates CMake source paths/target wiring and the pure C++ test targets only; the stub did not provide Qt headers/libraries and is not a substitute for a real Qt 6 build.
- AddressSanitizer + UndefinedBehaviorSanitizer build of the pure Banker engine tests — passed.
- `bash -n scripts/*.sh` — passed.
- `git apply --stat` parses the Member 1 and Member 2 xv6 patch files; Member 2's Makefile addition is a separate valid patch.

## Not verified here
- Full Qt 6 application configure/build/run. This preparation environment does not have `Qt6Config.cmake` or the `Qt6Widgets` pkg-config package. Install the packages in the root README and run `./scripts/build.sh` inside Ubuntu VMware.
- Full Qt UI interactions and end-to-end Graph → Banker → Recovery → Banker acknowledgement → Graph refresh. These require the complete desktop app on Ubuntu with Qt 6 installed.
- Applying xv6 patches, QEMU boot and all three user tests (`dlwatchtest`, `procclaimtest`, `recovertest`). The team must pin its xv6-riscv commit, apply the coordinated patches and run the tests in QEMU.

No full Qt or xv6 success is claimed until those checks are run in the target environment. The Member 3 recovery FIFO acknowledgement and post-commit graph-refresh flow also require a full Qt runtime test.

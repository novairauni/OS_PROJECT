# xv6-riscv contributions

The desktop Qt application and xv6/QEMU kernel lab are separate build targets. Pin one exact MIT xv6-riscv commit before applying any member patch.

- Member 1: `patches/member1_dlwatch.patch`, `user_tests/dlwatchtest.c`, see `README_MEMBER1.md`.
- Member 2: `patches/member2_setprocclaim.patch` plus `patches/member2_makefile.patch`, `user_tests/procclaimtest.c`, see `README_MEMBER2.md`.
- Member 3: `patches/member3_recoverproc.patch`, `user_tests/recovertest.c`, see `README_MEMBER3.md`.

## Coordinated syscall IDs
The target upstream `riscv` branch has `SYS_sync=22`. The group reserves 23 for `dlwatch`, 24 for `setprocclaim`, and 25 for `recoverproc`. The Member 1 patch in this repository is aligned to 23. Member 3 must use 25. Review all syscall-table, process-structure and lifecycle edits together.

Do not claim that the patches build or boot until `git apply --check`, `make clean`, `make qemu`, and each user test succeed on the pinned commit.

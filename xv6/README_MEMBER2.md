# Member 2 xv6 contribution — `setprocclaim(int max_children)`

## Behaviour
- `setprocclaim(n)` sets the calling parent's maximum number of concurrently active children.
- `n < 0` is rejected with `-1`.
- `n == 0` disables the limit (unlimited).
- `fork()`/`kfork()` atomically checks and reserves a child slot under `wait_lock`.
- A failed allocation/copy does not consume a slot; a rejected fork cleans up the newly allocated child structure.
- `wait()`/`kwait()` releases the slot only when the child is actually reaped.
- Lowering a limit below the current active count is permitted; subsequent forks fail until the count drops below the new limit.

This is a simplified per-parent child-process claim limit for demonstrating process-resource reservation in xv6. It is **not** Banker's Algorithm inside the kernel.

## Files
- `patches/member2_setprocclaim.patch`: syscall, per-process fields, fork enforcement, wait/reap release and user test source.
- `patches/member2_makefile.patch`: adds `_procclaimtest` to `UPROGS`.
- `user_tests/procclaimtest.c`: standalone copy of the user test.

## Coordinated syscall numbers
The upstream `riscv` branch currently defines `SYS_sync` as 22. For the team patch set, reserve:

| Syscall | Number |
|---|---:|
| Existing `sync` | 22 |
| Member 1 `dlwatch` | 23 |
| Member 2 `setprocclaim` | 24 |
| Member 3 `recoverproc` | 25 |

Member 1's patch in this repository has been adjusted to use 23. Member 3 must use 25. All three patches must target the **same pinned xv6-riscv commit** and be reviewed together because they touch shared process/syscall files.

## Apply and test

```bash
cd ~/Projects/xv6-riscv
git rev-parse HEAD
# Record this hash in Deadlock-Studio/docs/ENVIRONMENT.md

git apply --check /path/to/Deadlock-Studio/xv6/patches/member1_dlwatch.patch
git apply /path/to/Deadlock-Studio/xv6/patches/member1_dlwatch.patch

git apply --check /path/to/Deadlock-Studio/xv6/patches/member2_setprocclaim.patch
git apply /path/to/Deadlock-Studio/xv6/patches/member2_setprocclaim.patch
git apply --check /path/to/Deadlock-Studio/xv6/patches/member2_makefile.patch
git apply /path/to/Deadlock-Studio/xv6/patches/member2_makefile.patch

make clean
make qemu
```

At the xv6 shell:

```text
procclaimtest
```

Expected evidence: limit set to 2; third fork rejected; one child reaped; a later fork succeeds; test prints `PASS`. Actual build/boot/test must be run against the team's pinned clone. The project specification does not pin a commit, so this package does not claim QEMU verification.

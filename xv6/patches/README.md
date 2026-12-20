# xv6 patches

Pinned xv6-riscv commit: **fa2ddcb** (2026-11-05, "usertests: bound the zero-length pipe read regression test").

| Patch | Applies to | Verified |
|---|---|---|
| `member1_dlwatch_fa2ddcb.patch` | fa2ddcb | builds with -Werror; `dlwatchtest`, `forktest` pass in QEMU |
| `member2_setprocclaim_fa2ddcb.patch` | fa2ddcb + Member 1 patch | builds; `procclaimtest`, `forktest` pass in QEMU |
| `member1_dlwatch.patch`, `member2_setprocclaim.patch`, `member2_makefile.patch` | none (kept for reference) | did not apply to any xv6-riscv commit |
| `member3_recoverproc_fa2ddcb.patch` | fa2ddcb + Member 1 + Member 2 patches | builds; `recovertest`, `dlwatchtest`, `procclaimtest`, `forktest`, `usertests -q` pass in QEMU |
| `member3_recoverproc.patch` | none (kept for reference) | did not apply: malformed hunk headers, and written for an older xv6 |

Changes made while porting:
- `argint()` returns `void` in current xv6-riscv, so `argint(...) < 0` checks were removed.
- `sleep()` is named `pause()` in current user space; `dlwatchtest` uses `pause(1)`.
- `setprocclaim`: the child slot is now checked and reserved under `wait_lock` **before** `allocproc()`.
  The original check ran after the parent's open files and cwd were duplicated into the child,
  then freed the child without releasing them, which leaked file and inode references.
- `recoverproc`: the original only set a `recover_requested` flag and woke a sleeping target. A victim
  blocked inside the kernel (pipe read, `wait`, `pause`) re-checks only `killed`, so it went straight back
  to sleep and was never recovered: exactly the deadlock case. `krecover()` in `proc.c` now also sets
  `killed`, so the victim leaves its sleep loop and exits with status -1. pid 1 (init) is refused,
  because init exiting panics the kernel. The `trap.c` hook is no longer needed.
- `recovertest` now checks invalid pids, init protection, a pipe-blocked victim, a sleeping victim
  (both must be recovered within 20 ticks with status -1) and an already-reaped pid.

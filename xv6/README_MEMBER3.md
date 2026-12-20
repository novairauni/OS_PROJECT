# Member 3 xv6 contribution — `recoverproc(int pid)`

## Contract

`recoverproc(pid)` is a controlled recovery request inside the xv6 teaching kernel. It:

1. Rejects non-positive, unknown, unused and already-zombie PIDs.
2. Refuses pid 1 (init): init exiting panics xv6.
3. Marks a live target process with `recover_requested` **and** `killed` while holding that process's lock, so a
   victim blocked inside the kernel (pipe read, `wait`, `pause`) leaves its sleep loop instead of sleeping again.
4. If the target is sleeping, changes it to `RUNNABLE`. It exits with status `-1` on its way back to user mode
   (the existing `killed` check in `usertrap()`).
5. The parent reaps the victim using the ordinary `wait()` call.

This syscall does not interact with Ubuntu host processes. It is independent of the desktop simulation and is only built into xv6-riscv/QEMU.

## Files

- `patches/member3_recoverproc_fa2ddcb.patch` (pinned xv6-riscv `fa2ddcb`, applied after Members 1 and 2)
- `user_tests/recovertest.c`

## Coordinated syscall number

The shared integration contract reserves syscall 25 for Member 3 (`sync`=22, `dlwatch`=23, `setprocclaim`=24, `recoverproc`=25). Apply the Member 1 `dlwatch` patch and Member 2 `setprocclaim` patches first, then apply this Member 3 patch to the same pinned xv6-riscv commit. Review the combined syscall table and process/trap changes together.

## Apply and test

```bash
cd ~/Projects/xv6-riscv
# Record the pinned source commit before patching.
git rev-parse HEAD

"/path/to/Deadlock-Studio/scripts/apply_member3_xv6.sh" "$PWD"
# The helper checks/applies the patch and copies user_tests/recovertest.c
# into user/recovertest.c. The patch adds _recovertest to UPROGS.
make clean
make qemu
```

At the xv6 shell:

```text
recovertest
```

Expected evidence: the child is created, sleeps, is marked for recovery, is awakened, exits at a safe trap return, and is reaped by its parent. The test prints `PASS` only if the expected child PID is reaped.

**Verification status:** this environment does not contain the team's xv6-riscv source tree or QEMU toolchain. The patch is a coordinated implementation draft and has not been applied, compiled or boot-tested here. Validate its context against the exact pinned team commit before treating it as a verified patch.

# Member 1 xv6 contribution — `dlwatch(int enable)`

See `patches/member1_dlwatch.patch` and `user_tests/dlwatchtest.c`.

The syscall number is 23 in the coordinated team layout (`sync=22`, `dlwatch=23`, `setprocclaim=24`, `recoverproc=25`). Pin xv6-riscv first, then review/apply all patches together. Build/boot and run `dlwatchtest` in QEMU before claiming completion.

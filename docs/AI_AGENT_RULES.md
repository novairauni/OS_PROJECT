# AI agent rules for this repository

1. Read the uploaded team specification and this repository before editing.
2. Work only on the assigned member-owned files unless the integration lead approves a shared-contract change.
3. Keep the desktop app configurable, buildable and runnable after every task.
4. Keep algorithms independent from Qt widgets and cover them with deterministic tests.
5. Never fake benchmark values, test output or screenshots.
6. Signal handlers may only set `sig_atomic_t` flags or use async-signal-safe operations.
7. Use RAII/checked POSIX calls; join threads, reap every owned child and remove only FIFOs created by this run.
8. Simulated process/resource actions must never terminate arbitrary host processes.
9. Keep xv6 separate from the desktop build; pin one exact xv6-riscv commit before applying patches.
10. Report commands actually run and disclose anything not compiled/tested.

#!/usr/bin/env bash
# Member 3 xv6 patch (recoverproc, syscall 25). Apply the Member 1 and Member 2 patches first:
# syscall numbers are coordinated as sync=22, dlwatch=23, setprocclaim=24, recoverproc=25.
# Generated against the pinned xv6-riscv commit below and run in QEMU there (recovertest,
# dlwatchtest, procclaimtest, forktest, usertests -q).
set -euo pipefail
PINNED_XV6_COMMIT=fa2ddcb
XV6_ROOT="${1:-${XV6_ROOT:-}}"
if [[ -z "$XV6_ROOT" || ! -d "$XV6_ROOT/kernel" || ! -f "$XV6_ROOT/Makefile" ]]; then
  echo "Usage: $0 /path/to/xv6-riscv (at commit $PINNED_XV6_COMMIT, Member 1 and 2 patches applied)" >&2
  exit 2
fi
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PATCH="$ROOT/xv6/patches/member3_recoverproc_fa2ddcb.patch"
echo "xv6 commit: $(git -C "$XV6_ROOT" rev-parse HEAD)"
if [[ "$(git -C "$XV6_ROOT" rev-parse --short=7 HEAD)" != "$PINNED_XV6_COMMIT" ]]; then
  echo "xv6 is not at the pinned commit. Run: git -C \"$XV6_ROOT\" checkout $PINNED_XV6_COMMIT" >&2
  exit 2
fi
if ! grep -q "SYS_setprocclaim" "$XV6_ROOT/kernel/syscall.h"; then
  echo "Apply the Member 1 and Member 2 patches first (member1_dlwatch_fa2ddcb.patch, member2_setprocclaim_fa2ddcb.patch)." >&2
  exit 2
fi
git -C "$XV6_ROOT" apply --check "$PATCH"
git -C "$XV6_ROOT" apply "$PATCH"
echo "Member 3 recoverproc patch applied (it also adds user/recovertest.c)."
echo "Next: cd '$XV6_ROOT' && make clean && make qemu, then run recovertest in the xv6 shell."

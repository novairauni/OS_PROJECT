#!/usr/bin/env bash
# Member 2 xv6 patch (setprocclaim, syscall 24). Apply Member 1's patch first:
# the syscall numbers are coordinated as sync=22, dlwatch=23, setprocclaim=24.
# Generated against the pinned xv6-riscv commit below and run in QEMU there
# (procclaimtest, forktest).
set -euo pipefail
PINNED_XV6_COMMIT=fa2ddcb
if [[ $# -ne 1 ]]; then
  echo "Usage: $0 /path/to/xv6-riscv (at commit $PINNED_XV6_COMMIT, Member 1 patch applied)" >&2
  exit 2
fi
XV6_ROOT="$(cd "$1" && pwd)"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$XV6_ROOT"
echo "xv6 commit: $(git rev-parse HEAD)"
if [[ "$(git rev-parse --short=7 HEAD)" != "$PINNED_XV6_COMMIT" ]]; then
  echo "xv6 is not at the pinned commit. Run: git checkout $PINNED_XV6_COMMIT" >&2
  exit 2
fi
if ! grep -q "SYS_dlwatch" kernel/syscall.h; then
  echo "Apply the Member 1 patch first (member1_dlwatch_fa2ddcb.patch)." >&2
  exit 2
fi
git apply --check "$ROOT/xv6/patches/member2_setprocclaim_fa2ddcb.patch"
git apply "$ROOT/xv6/patches/member2_setprocclaim_fa2ddcb.patch"
echo "Member 2 patch applied. Run: make clean && make qemu; then execute procclaimtest."

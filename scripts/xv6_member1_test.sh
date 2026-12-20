#!/usr/bin/env bash
# Member 1 xv6 patch (dlwatch, syscall 23).
# The patch is generated against the pinned xv6-riscv commit below and was built and
# run in QEMU there (dlwatchtest, forktest). Other commits are not supported.
set -euo pipefail
PINNED_XV6_COMMIT=fa2ddcb
: "${XV6_DIR:?Set XV6_DIR to an xv6-riscv clone}"
PATCH_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)/xv6/patches"
if [[ "$(git -C "$XV6_DIR" rev-parse --short=7 HEAD)" != "$PINNED_XV6_COMMIT" ]]; then
  echo "xv6 is not at the pinned commit. Run: git -C \"$XV6_DIR\" checkout $PINNED_XV6_COMMIT" >&2
  exit 2
fi
git -C "$XV6_DIR" apply --check "$PATCH_DIR/member1_dlwatch_fa2ddcb.patch"
printf "Patch check passed. Apply it with:\n  git -C \"%s\" apply \"%s/member1_dlwatch_fa2ddcb.patch\"\n" "$XV6_DIR" "$PATCH_DIR"

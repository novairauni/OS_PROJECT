#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="${TMPDIR:-/tmp}/deadlock_studio_recovery_engine_tests"
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror \
  -I"$ROOT/shared/include" -I"$ROOT/member2_bankers/include" -I"$ROOT/member3_recovery/include" \
  "$ROOT/member2_bankers/src/banker_engine.cpp" \
  "$ROOT/member3_recovery/src/recovery_validator.cpp" \
  "$ROOT/member3_recovery/src/victim_selector.cpp" \
  "$ROOT/member3_recovery/src/resource_releaser.cpp" \
  "$ROOT/member3_recovery/src/recovery_engine.cpp" \
  "$ROOT/member3_recovery/tests/recovery_engine_tests.cpp" -pthread -o "$OUT"
"$OUT"

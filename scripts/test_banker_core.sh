#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT="$ROOT/build/banker_engine_tests_standalone"
mkdir -p "$ROOT/build"
g++ -std=c++17 -Wall -Wextra -Wpedantic -Werror \
  -I"$ROOT/member2_bankers/include" -I"$ROOT/shared/include" \
  "$ROOT/member2_bankers/src/banker_engine.cpp" \
  "$ROOT/member2_bankers/tests/banker_engine_tests.cpp" \
  -o "$OUT"
"$OUT"

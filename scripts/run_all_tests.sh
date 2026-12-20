#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
[[ -x "$ROOT/build/graph_core_tests" && -x "$ROOT/build/banker_engine_tests" && -x "$ROOT/build/recovery_engine_tests" && -x "$ROOT/build/worker_group_tests" && -x "$ROOT/build/graph_service_tests" ]] || "$ROOT/scripts/build.sh"
ctest --test-dir "$ROOT/build" --output-on-failure

#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
[[ -x "$ROOT/build/deadlock_studio" ]] || "$ROOT/scripts/build.sh"
exec "$ROOT/build/deadlock_studio" "$@"

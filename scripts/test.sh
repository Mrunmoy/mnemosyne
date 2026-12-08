#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
mode=${1:-Debug}
if [[ $# -gt 0 ]]; then shift; fi
"$root/scripts/build.sh" "$mode" "$@"
ctest --test-dir "${MNEMOSYNE_BUILD_DIR:-$root/build/$mode}" --output-on-failure

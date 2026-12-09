#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
mode=${1:-Debug}
if [[ $# -gt 0 ]]; then shift; fi
"$root/scripts/build.sh" "$mode" "$@"
ctest --test-dir "${MNEMOSYNE_BUILD_DIR:-$root/build/$mode}" --output-on-failure

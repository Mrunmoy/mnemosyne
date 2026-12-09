#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
mode=${1:-Debug}
case "$mode" in Debug|Release|MinSizeRel|RelWithDebInfo) ;; *) printf 'Usage: %s [Debug|Release|MinSizeRel|RelWithDebInfo] [cmake options...]\n' "$0" >&2; exit 2 ;; esac
if [[ $# -gt 0 ]]; then shift; fi
build=${MNEMOSYNE_BUILD_DIR:-"$root/build/$mode"}
cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE="$mode" "$@"
cmake --build "$build" --parallel "${MNEMOSYNE_JOBS:-2}"

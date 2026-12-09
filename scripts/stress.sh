#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=${MNEMOSYNE_BUILD_DIR:-"$root/build/stress"}
MNEMOSYNE_BUILD_DIR="$build" "$root/scripts/build.sh" Release
exec "$build/qualification_campaign" --seconds 0 "$@"

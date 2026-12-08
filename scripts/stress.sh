#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build=${MNEMOSYNE_BUILD_DIR:-"$root/build/stress"}
MNEMOSYNE_BUILD_DIR="$build" "$root/scripts/build.sh" Release
exec "$build/qualification_campaign" --seconds 0 "$@"

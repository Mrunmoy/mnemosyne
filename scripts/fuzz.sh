#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
kind=${1:-heap}
seconds=${2:-60}
case "$kind" in heap|segregated|tlsf_bounded|compact_heap|tlsf_geometry|recovery|static_allocators|frames|regions) ;; *) printf 'Unknown fuzz target: %s\n' "$kind" >&2; exit 2 ;; esac
[[ "$seconds" =~ ^[1-9][0-9]*$ ]] || exit 2
build=${MNEMOSYNE_BUILD_DIR:-"$root/build/fuzz"}
cmake -S "$root" -B "$build" -G Ninja -DCMAKE_CXX_COMPILER="${CXX:-clang++}" -DCMAKE_BUILD_TYPE=RelWithDebInfo -DMNEMOSYNE_FUZZ=ON -DMNEMOSYNE_BUILD_TESTS=OFF
cmake --build "$build" --target "fuzz_$kind" --parallel "${MNEMOSYNE_JOBS:-2}"
corpus=$(mktemp -d /tmp/mnemosyne-fuzz-corpus.XXXXXX)
seeds="$root/tests/fuzz_corpus/$kind"
[[ -d "$seeds" ]] || seeds="$root/tests/fuzz_corpus/heap"
cp "$seeds"/* "$corpus/"
printf 'Writable corpus: %s\n' "$corpus"
"$build/fuzz_$kind" "$corpus" -seed="${MNEMOSYNE_FUZZ_SEED:-1729}" -max_total_time="$seconds" -max_len=1024 -print_final_stats=1

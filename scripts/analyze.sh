#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
command -v "${CLANG_TIDY:-clang-tidy}" >/dev/null
exec "${CLANG_TIDY:-clang-tidy}" "$root/tests/core_probe.cpp" -checks='-*,clang-analyzer-*' -warnings-as-errors='*' -- -std=c++20 -I"$root/include" "$@"

#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
case "${1:---check}" in
 --check)
  missing=0
  for tool in cmake ninja g++ python3; do
   if command -v "$tool" >/dev/null; then printf 'Found %s\n' "$tool"; else printf 'Missing %s\n' "$tool" >&2; missing=1; fi
  done
  exit "$missing"
  ;;
 --print-debian)
  printf '%s\n' 'sudo apt-get update' 'sudo apt-get install g++ clang cmake ninja-build python3 clang-format clang-tidy shellcheck gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib g++-aarch64-linux-gnu qemu-system-arm qemu-user'
  ;;
 *) printf 'Usage: %s [--check|--print-debian]\n' "$0" >&2; exit 2 ;;
esac

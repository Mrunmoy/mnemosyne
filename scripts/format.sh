#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
mode=${1:---check}
case "$mode" in --check) flags=(--dry-run --Werror) ;; --fix) flags=(-i) ;; *) printf 'Usage: %s [--check|--fix]\n' "$0" >&2; exit 2 ;; esac
command -v "${CLANG_FORMAT:-clang-format}" >/dev/null
while IFS= read -r -d '' file; do
 "${CLANG_FORMAT:-clang-format}" "${flags[@]}" "$file"
done < <(find "$root/include" "$root/src" "$root/tests" "$root/examples" -type f \( -name '*.hpp' -o -name '*.cpp' -o -name '*.h' \) -print0)

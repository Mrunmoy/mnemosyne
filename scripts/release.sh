#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
case "${1:-help}" in
 next-version)
  python3 - "$root" <<'PY'
import re,subprocess,sys
versions=[tuple(map(int,m.groups())) for tag in subprocess.check_output(['git','-C',sys.argv[1],'tag','--list'],text=True).splitlines() if (m:=re.fullmatch(r'v(\d+)\.(\d+)\.(\d+)',tag))]
if not versions:print('v0.1.0')
else:
 major,minor,patch=max(versions);print(f'v{major}.{minor}.{patch+1}')
PY
  ;;
 package) shift; exec "$root/scripts/package.sh" "$@" ;;
 help|--help|-h) printf 'Usage: %s next-version | package [package options]\nLocal preparation only; publication is a separately gated workflow.\n' "$0" ;;
 *) printf 'Unknown release preparation command\n' >&2;exit 2 ;;
esac

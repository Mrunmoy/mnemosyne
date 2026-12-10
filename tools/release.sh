#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
cd "$root"
command_name=${1:-help}; if [[ $# -gt 0 ]]; then shift; fi
case "$command_name" in
 package)
  version=0.1.0
  if [[ $# -gt 0 && $1 != -* ]]; then version=${1#v}; shift; fi
  exec python3 "$root/tools/package.py" --version "$version" "$@"
  ;;
 next-version) exec "$root/scripts/release.sh" next-version ;;
 list)
  if [[ ${1:-} == --remote ]]; then exec gh release list --repo Mrunmoy/mnemosyne; fi
  git tag --list 'v*' --sort=-version:refname
  ;;
 check) exec python3 "$root/tools/check_release.py" "${1:-dist/v0.1.0}" ;;
 trigger)
  if [[ ${1:-} == --dry-run ]]; then
   printf '%s\n' 'Disabled until owner authorization and MNEMOSYNE_RELEASES_ENABLED=true.' 'Prepared dispatch: gh workflow run release.yml --ref main -f revision=<exact-main-sha> -f version=v0.1.0'
   exit 0
  fi
  if [[ ${MNEMOSYNE_ALLOW_RELEASE_DISPATCH:-0} != 1 ]]; then echo 'Release dispatch is disabled. Explicit owner authorization is required.' >&2; exit 2; fi
  revision=${1:?Supply exact qualified main commit}; version=${2:-v0.1.0}
  [[ $revision =~ ^[0-9a-f]{40}$ && $version =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]] || exit 2
  exec gh workflow run release.yml --repo Mrunmoy/mnemosyne --ref main -f "revision=$revision" -f "version=$version"
  ;;
 help|-h|--help)
  printf '%s\n' 'Usage: tools/release.sh package [VERSION] [--revision SHA --output DIR]' '       tools/release.sh next-version | list [--remote] | check [DIR]' '       tools/release.sh trigger --dry-run' '       tools/release.sh trigger EXACT_MAIN_SHA [VERSION] (disabled by default)' 'Package/check are local. Trigger requires explicit owner authorization; no command pushes or tags locally.'
  ;;
 *) echo 'Unknown release command' >&2; exit 2 ;;
esac

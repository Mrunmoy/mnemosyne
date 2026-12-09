#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Verify frozen production token streams, permitting comments and formatting only."""
import hashlib,json,pathlib,re,sys
root=pathlib.Path(__file__).resolve().parent.parent
# Preserve string/character literal contents; discard only comments and whitespace.
pattern=re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|[A-Za-z_][A-Za-z_0-9]*|[0-9]+|[^\s]',re.S)
def digest(source):
    tokens=[m.group(0) for m in pattern.finditer(source) if not m.group(0).startswith(('//','/*'))]
    return hashlib.sha256(json.dumps(tokens,separators=(',',':')).encode()).hexdigest()
def main():
    manifest=json.loads((root/'reports/feature-freeze.json').read_text())
    actual={str(p.relative_to(root)) for folder in ['include','src'] for p in (root/folder).rglob('*') if p.suffix in ['.cpp','.hpp']}
    if actual != set(manifest['token_sha256']):raise SystemExit('Frozen production file set changed')
    mismatches=[p for p,h in manifest['token_sha256'].items() if digest((root/p).read_text())!=h]
    if mismatches:raise SystemExit('Frozen production tokens changed: '+', '.join(mismatches))
    print(f"PASS {len(manifest['token_sha256'])} production files match frozen tokens at {manifest['revision']}")
if __name__=='__main__':main()

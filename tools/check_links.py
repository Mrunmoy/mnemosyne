#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Check relative Markdown document links without contacting external sites."""
import pathlib, re, urllib.parse
root = pathlib.Path(__file__).resolve().parents[1]
files = [root/'README.md', *root.glob('docs/*.md'), *root.glob('examples/**/*.md')]
failed = []
for file in files:
    for target in re.findall(r'\[[^\]]*\]\(([^)]+)\)', file.read_text()):
        if target.startswith(('http:', 'https:', 'mailto:', '#')):
            continue
        path = urllib.parse.unquote(target.split('#', 1)[0].split('?', 1)[0])
        if path and not (file.parent/path).exists():
            failed.append(f'{file.relative_to(root)}: {target}')
if failed:
    raise SystemExit('\n'.join(failed))
print(f'PASS relative documentation links in {len(files)} files')

#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Snapshot pinned upstream inputs and execute the real FreeRTOS POSIX regression."""
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

here = Path(__file__).resolve().parent
if len(sys.argv) != 2:
    raise SystemExit('usage: run.py /path/to/FreeRTOS-Kernel')
upstream = Path(sys.argv[1]).resolve()
root = Path(tempfile.mkdtemp(prefix='mnemosyne-freertos-'))
snapshot = root / 'source'
manifest = here / 'kernel.sha256'
for line in manifest.read_text().splitlines():
    expected, relative = line.split('  ', 1)
    destination = snapshot / relative
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(upstream / relative, destination)
    actual = hashlib.sha256(destination.read_bytes()).hexdigest()
    if actual != expected:
        raise SystemExit(f'pinned FreeRTOS source mismatch: {relative}; snapshot retained at {root}')
print(f'Pinned source snapshot: {snapshot}', flush=True)
print(f'Manifest SHA256: {hashlib.sha256(manifest.read_bytes()).hexdigest()}', flush=True)
build = root / 'build'
subprocess.run(['cmake', '-S', str(here), '-B', str(build), '-G', 'Ninja',
                '-DCMAKE_BUILD_TYPE=Release', f'-DFREERTOS_KERNEL_DIR={snapshot}'], check=True)
subprocess.run(['cmake', '--build', str(build)], check=True)
subprocess.run(['ctest', '--test-dir', str(build), '--output-on-failure', '-V'], check=True)

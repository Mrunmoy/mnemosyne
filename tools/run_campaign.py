#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Build a committed source snapshot and retain complete endurance provenance."""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile
import time

p = argparse.ArgumentParser()
p.add_argument('--revision', default='HEAD')
p.add_argument('--allocator', choices=['external', 'compact', 'tlsf', 'tlsf_checked', 'tlsf_configured'], default='tlsf')
p.add_argument('--seconds', type=float, default=28800)
p.add_argument('--operations', type=int, default=0)
p.add_argument('--bytes', type=int, default=65536)
p.add_argument('--slots', type=int, default=128)
p.add_argument('--descriptors', type=int, default=256)
p.add_argument('--seed', type=int, default=1984)
p.add_argument('--distribution', choices=['mixed', 'boundary', 'bimodal'], default='mixed')
p.add_argument('--verify-period', type=int, default=128)
p.add_argument('--report-seconds', type=float, default=30)
p.add_argument('--nice', type=int, choices=range(20), default=15)
p.add_argument('--cpu-count', type=int, default=2)
p.add_argument('--output', type=Path)
a = p.parse_args()
repo = Path(__file__).resolve().parent.parent
revision = subprocess.check_output(['git', '-C', str(repo), 'rev-parse', '--verify', a.revision + '^{commit}'], text=True).strip()
root = a.output.resolve() if a.output else Path(tempfile.mkdtemp(prefix='mnemosyne-campaign-'))
root.mkdir(parents=True, exist_ok=True)
if (root / 'manifest.json').exists():
    raise SystemExit('refusing to overwrite a campaign manifest')
source = root / 'source'
source.mkdir()
archive = root / 'source.tar'
with archive.open('wb') as output:
    subprocess.run(['git', '-C', str(repo), 'archive', revision], stdout=output, check=True)
subprocess.run(['tar', '-xf', str(archive), '-C', str(source)], check=True)
compiler = shlex.split(os.environ.get('CXX', 'g++'))
binary = root / 'campaign'
compile_command = compiler + ['-std=c++20', '-O3', '-g', '-UNDEBUG', '-Wall', '-Wextra', '-Werror', '-I' + str(source / 'include'), str(source / 'tests/qualification_campaign.cpp'), '-o', str(binary)]
with (root / 'build.log').open('w') as log:
    subprocess.run(compile_command, stdout=log, stderr=subprocess.STDOUT, check=True)
command = ['nice', '-n', str(a.nice), str(binary)]
for key in ['allocator', 'seconds', 'operations', 'bytes', 'slots', 'descriptors', 'seed', 'distribution', 'verify_period', 'report_seconds']:
    command += ['--' + key.replace('_', '-'), str(getattr(a, key))]
if a.cpu_count < 1: raise SystemExit('cpu-count must be positive')
cpus = sorted(os.sched_getaffinity(0))[-a.cpu_count:] if hasattr(os, 'sched_getaffinity') else None
manifest = {
    'cpu_affinity': cpus,
    'commit': revision,
    'source_archive_sha256': hashlib.sha256(archive.read_bytes()).hexdigest(),
    'binary_sha256': hashlib.sha256(binary.read_bytes()).hexdigest(),
    'compiler': subprocess.check_output(compiler + ['--version'], text=True).splitlines()[0],
    'compile_command': compile_command,
    'execution_command': command,
    'started_utc': datetime.datetime.now(datetime.timezone.utc).isoformat(),
    'configuration': {key: str(value) if isinstance(value, Path) else value for key, value in vars(a).items()},
}
(root / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
print(f'Campaign {revision} at {root}', flush=True)
started = time.monotonic()
with (root / 'results.jsonl').open('w') as out, (root / 'stderr.log').open('w') as err:
    completed = subprocess.run(command, stdout=out, stderr=err, preexec_fn=(lambda: os.sched_setaffinity(0, cpus)) if cpus else None)
result = {'returncode': completed.returncode, 'wall_seconds': time.monotonic() - started, 'ended_utc': datetime.datetime.now(datetime.timezone.utc).isoformat()}
last = None
with (root / 'results.jsonl').open() as stream:
    for line in stream:
        last = json.loads(line)
result['final'] = last
valid = completed.returncode == 0 and last and last.get('final') and last.get('live') == 0 and last.get('free_bytes') == last.get('heap_capacity')
if a.seconds > 0:
    valid = valid and last.get('elapsed_seconds', 0) >= a.seconds
result['passed'] = bool(valid)
(root / 'completion.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result), flush=True)
raise SystemExit(0 if valid else 1)

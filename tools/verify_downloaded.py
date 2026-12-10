#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Verify downloaded release packages using only their extracted public contents."""
import argparse, json, os, pathlib, subprocess, tempfile
p = argparse.ArgumentParser()
p.add_argument('directory', type=pathlib.Path)
p.add_argument('--arm', action='store_true')
a = p.parse_args()
root = a.directory.resolve()
source = pathlib.Path(__file__).resolve().parents[1]
subprocess.run(['python3', str(source/'tools/check_release.py'), str(root)], check=True)
work = pathlib.Path(tempfile.mkdtemp(prefix='mnemosyne-downloaded-'))
results = []
for policy in ['throwing', 'noexcept']:
    suffix = '-noexcept' if policy == 'noexcept' else ''
    archive = next(root.glob('*-linux-x86_64'+suffix+'.tar.gz'))
    extracted = work/policy; extracted.mkdir()
    subprocess.run(['tar', '-xf', str(archive), '-C', str(extracted)], check=True)
    prefix = next(extracted.iterdir())
    if policy == 'throwing':
        for kind in ['pool', 'heap', 'pmr', 'runtime']:
            build = work/('consumer-'+kind)
            subprocess.run(['cmake', '-S', str(prefix/'examples/consumer'), '-B', str(build), '-GNinja', '-DCMAKE_PREFIX_PATH='+str(prefix), '-DMNEMOSYNE_CONSUMER_KIND='+kind], check=True)
            subprocess.run(['cmake', '--build', str(build), '--parallel', '2'], check=True)
            subprocess.run([str(build/'consumer')], check=True)
            if kind == 'pool':
                symbols = subprocess.check_output(['nm', '-C', str(build/'consumer')], text=True)
                if any(n in symbols for n in ['first_fit_heap', 'tlsf_bounded', 'mnemosyne::runtime']):
                    raise SystemExit('Pool consumer linked unrelated allocator')
            results.append(kind)
    build = work/('examples-'+policy)
    subprocess.run(['cmake', '-S', str(prefix/'examples'), '-B', str(build), '-GNinja', '-DCMAKE_PREFIX_PATH='+str(prefix), '-DCMAKE_BUILD_TYPE=Release'], check=True)
    subprocess.run(['cmake', '--build', str(build), '--parallel', '2'], check=True)
    subprocess.run(['ctest', '--test-dir', str(build), '--output-on-failure'], check=True)
    results.append('focused-'+policy)
if a.arm:
    archive = next(root.glob('*-arm-cortex-m4-noexcept.tar.gz'))
    extracted = work/'arm'; extracted.mkdir()
    subprocess.run(['tar', '-xf', str(archive), '-C', str(extracted)], check=True)
    prefix = next(extracted.iterdir())
    env = dict(os.environ, MNEMOSYNE_SOURCE_ROOT=str(source), MNEMOSYNE_INSTALLED_PREFIX=str(prefix), ARM_BUILD_DIR=str(work/'arm-consumer'), ARM_BOARD='mps2-an386')
    subprocess.run(['bash', str(source/'tools/build.sh'), 'consume', '--arm'], env=env, check=True)
    results.append('arm-extracted-QEMU')
report = {'download_directory':str(root), 'source_directory':str(source), 'work_directory':str(work), 'passed':results, 'source_commit':json.loads((root/'provenance.json').read_text())['source_commit']}
(work/'verification.json').write_text(json.dumps(report, indent=2)+'\n')
print(json.dumps(report, indent=2))

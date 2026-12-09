#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Build real pinned native RTOS allocators and run identical bounded traces."""
import hashlib, os, pathlib, subprocess, sys, tempfile
if len(sys.argv)!=3: raise SystemExit('usage: run.py /path/to/threadx-git /path/to/freertos-kernel-git')
here=pathlib.Path(__file__).resolve().parent
root=pathlib.Path(tempfile.mkdtemp(prefix='mnemosyne-compare-'))
for name,repo,commit,paths in [('threadx',sys.argv[1],'4b6e8100d932a3a67b34c6eb17f84f3bffb9e2ae',['common','ports/linux','LICENSE.txt']),('freertos',sys.argv[2],'89592801dd8b73329a7583719b7e3567b50910e5',[])]:
 source=root/name;source.mkdir();archive=root/(name+'.tar')
 with archive.open('wb') as out: subprocess.run(['git','-C',repo,'archive',commit,*paths],stdout=out,check=True)
 print(name,commit,'archive SHA256',hashlib.sha256(archive.read_bytes()).hexdigest(),flush=True)
 subprocess.run(['tar','-xf',str(archive),'-C',str(source)],check=True)
for header in ['compact_heap.hpp','tlsf_bounded.hpp']:
 print(header,hashlib.sha256((here/'../../include/mnemosyne'/header).read_bytes()).hexdigest(),flush=True)
build=root/'build'
subprocess.run(['cmake','-S',str(here),'-B',str(build),'-GNinja','-DTHREADX_DIR='+str(root/'threadx'),'-DFREERTOS_DIR='+str(root/'freertos')],check=True)
subprocess.run(['cmake','--build',str(build),'-j4'],check=True)
subprocess.run(['g++','--version'],check=True)
heap_object=next(build.rglob('heap_4.c.o'))
sections=subprocess.check_output(['size','-A',str(heap_object)],text=True)
bss=[line.split() for line in sections.splitlines() if line.startswith('.bss')]
assert len(bss)==1 and int(bss[0][1])==64, 'heap4 control reservation must match actual .bss'
print('Verified heap4 object .bss: 64 bytes',flush=True)
subprocess.run(['nm','-S',str(heap_object)],check=True)
cpu=min(os.sched_getaffinity(0));print('Pinned CPU:',cpu,flush=True)
for repeat in range(3):
 print('Repeat:',repeat,flush=True)
 for name in ['bench_threadx','bench_freertos']:
  subprocess.run(['taskset','-c',str(cpu),str(build/name)],check=True,timeout=60)
print('Retained source/build:',root,flush=True)

#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Read pinned Git objects into /tmp; build and run Cortex-M4 ThreadX."""
import hashlib, os, pathlib, subprocess, sys, tempfile
here=pathlib.Path(__file__).resolve().parent
if len(sys.argv)!=2: raise SystemExit('usage: run.py /path/to/threadx (ARM_PREFIX and QEMU_ARM configure tools)')
commit='4b6e8100d932a3a67b34c6eb17f84f3bffb9e2ae'
root=pathlib.Path(tempfile.mkdtemp(prefix='mnemosyne-threadx-'))
archive=root/'source.tar'; source=root/'source';source.mkdir()
with archive.open('wb') as out:
 subprocess.run(['git','-C',sys.argv[1],'archive',commit,'common','ports/cortex_m4','LICENSE.txt'],stdout=out,check=True)
print('ThreadX commit:',commit,'archive SHA256:',hashlib.sha256(archive.read_bytes()).hexdigest(),flush=True)
subprocess.run(['tar','-xf',str(archive),'-C',str(source)],check=True)
subprocess.run([sys.executable,str(here/'build.py'),str(source),str(root/'build')],check=True)
exe=root/'build/threadx.elf'
print('ELF SHA256:',hashlib.sha256(exe.read_bytes()).hexdigest(),flush=True)
subprocess.run([os.environ.get('QEMU_ARM','qemu-system-arm'),'-M','mps2-an386','-nographic','-monitor','none','-serial','none','-semihosting-config','enable=on,target=native','-kernel',str(exe)],check=True,timeout=60)
print('Retained snapshot/build:',root)

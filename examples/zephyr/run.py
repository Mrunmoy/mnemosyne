#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Snapshot pinned Git objects; compile and run native_sim with host C++20."""
import hashlib, os, pathlib, subprocess, sys, tempfile
here=pathlib.Path(__file__).resolve().parent
if len(sys.argv)!=2: raise SystemExit('usage: run.py /path/to/zephyr')
commit='ec2bcaaad8a1696a9df1a41a019d0e09b4af2b88'
root=pathlib.Path(tempfile.mkdtemp(prefix='mnemosyne-zephyr-'));source=root/'source';source.mkdir()
archive=root/'source.tar'
with archive.open('wb') as out:
 subprocess.run(['git','-C',sys.argv[1],'archive',commit],stdout=out,check=True)
print('Zephyr commit:',commit,'archive SHA256:',hashlib.sha256(archive.read_bytes()).hexdigest(),flush=True)
subprocess.run(['tar','-xf',str(archive),'-C',str(source)],check=True)
env=dict(os.environ,ZEPHYR_BASE=str(source),ZEPHYR_TOOLCHAIN_VARIANT='host',CCACHE_DISABLE='1')
build=root/'build'
subprocess.run(['cmake','-S',str(here),'-B',str(build),'-GNinja','-DBOARD=native_sim/native/64','-DBUILD_VERSION='+commit,'-DZEPHYR_MODULES='+str(here/'module')],env=env,check=True)
subprocess.run(['cmake','--build',str(build),'-j4'],env=env,check=True)
exe=build/'zephyr/zephyr.exe'
print('Executable SHA256:',hashlib.sha256(exe.read_bytes()).hexdigest(),flush=True)
subprocess.run([str(exe)],check=True,timeout=60)
print('Retained snapshot/build:',root)

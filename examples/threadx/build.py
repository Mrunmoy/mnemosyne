#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
import os, pathlib, subprocess, sys
here=pathlib.Path(__file__).resolve().parent
source=pathlib.Path(sys.argv[1]).resolve(); build=pathlib.Path(sys.argv[2]).resolve(); build.mkdir(parents=True,exist_ok=True)
prefix=os.environ.get('ARM_PREFIX','arm-none-eabi-')
flags=['-mcpu=cortex-m4','-mthumb','-mfloat-abi=soft','-O2','-g','-ffunction-sections','-fdata-sections','-I'+str(source/'common/inc'),'-I'+str(source/'ports/cortex_m4/gnu/inc')]
objects=[]
inputs=list((source/'common/src').glob('*.c'))+list((source/'ports/cortex_m4/gnu/src').glob('*.S'))+[source/'ports/cortex_m4/gnu/example_build/tx_initialize_low_level.S',here/'startup.S',here/'main.cpp']
for i,p in enumerate(inputs):
 out=build/(str(i)+'.o');objects.append(str(out));cpp=p.suffix=='.cpp'
 extra=['-std=c++20','-fno-exceptions','-fno-rtti','-I'+str(here/'../../include')] if cpp else []
 subprocess.run([prefix+('g++' if cpp else 'gcc'),*flags,*extra,'-c',str(p),'-o',str(out)],check=True)
subprocess.run([prefix+'g++',*flags,'-nostartfiles','--specs=nosys.specs','-Wl,--gc-sections','-Wl,--defsym,_vectors=vector_table','-Wl,--defsym,__RAM_segment_used_end__=_bss_end','-T'+str(here/'../arm/mps2.ld'),*objects,'-o',str(build/'threadx.elf')],check=True)

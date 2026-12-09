#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Execute existing embedded acceptance with compact/configured heap backends."""
import argparse,hashlib,json,os,pathlib,re,shutil,subprocess,tempfile
p=argparse.ArgumentParser()
p.add_argument('--compiler',default=os.environ.get('ARM_CXX','arm-none-eabi-g++'))
p.add_argument('--qemu',default=os.environ.get('QEMU_ARM','qemu-system-arm'))
p.add_argument('--output',type=pathlib.Path)
a=p.parse_args();root=pathlib.Path(__file__).resolve().parent.parent
compiler=shutil.which(a.compiler);qemu=shutil.which(a.qemu)
if not compiler or not qemu: raise SystemExit('ARM compiler and QEMU executable are both required')
output=a.output or pathlib.Path(tempfile.mkdtemp(prefix='mnemosyne-allocator-firmware-'));output.mkdir(parents=True,exist_ok=True)
text=(root/'examples/arm/acceptance.cpp').read_text()
old_type=re.search(r'using heap_type\s*=\s*mnemosyne::first_fit_heap<256>;', text).group(0)
old_init=re.search(r'heap\s*=\s*::new\s*\(heap_object\)\s*heap_type\(std::span<std::byte>\{_heap_start,\s*heap_size\}\);', text).group(0)
if text.count(old_type)!=1 or text.count(old_init)!=1: raise SystemExit('acceptance fixture changed: review substitutions')
flags=['-std=c++20','-mcpu=cortex-m4','-mthumb','-mfloat-abi=soft','-Os','-g','-ffunction-sections','-fdata-sections','-fno-rtti','-fno-threadsafe-statics','-fno-builtin','-fstack-usage','-I'+str(root/'include')]
variants={'external_256':('mnemosyne/heap.hpp','mnemosyne::first_fit_heap<256>'), 'compact':('mnemosyne/compact_heap.hpp','mnemosyne::compact_heap'), 'tlsf_64k_S4':('mnemosyne/tlsf_bounded.hpp','mnemosyne::tlsf_bounded<false,65536,4>')}
for name,(header,kind) in variants.items():
 out=output/name;out.mkdir(exist_ok=True)
 initialization=old_init if name=='external_256' else 'heap=::new(heap_object) heap_type();\n    CHECK(heap->initialize(std::span<std::byte>{_heap_start,heap_size})==mnemosyne::error::none);'
 source=text.replace('#include <mnemosyne/heap.hpp>','#include <'+header+'>').replace(old_type,'using heap_type='+kind+';').replace(old_init,initialization)
 (out/'acceptance.cpp').write_text(source)
 script=(root/'examples/arm/mps2.ld').read_text().replace('. += 256K;','. += 64K;');(out/'mps2.ld').write_text(script)
 sources=[root/'src/runtime.cpp',root/'src/global_new.cpp',root/'src/global_c.cpp',out/'acceptance.cpp']
 for src in sources:subprocess.run([compiler,*flags,'-c',str(src),'-o',str(out/(src.stem+'.o'))],check=True)
 subprocess.run([compiler,'-mcpu=cortex-m4','-mthumb','-c',str(root/'examples/arm/startup.S'),'-o',str(out/'startup.o')],check=True)
 subprocess.run([compiler,'-mcpu=cortex-m4','-mthumb','-mfloat-abi=soft','-nostartfiles','--specs=nosys.specs','-Wl,--gc-sections,-Map,'+str(out/'acceptance.map'),'-T'+str(out/'mps2.ld'),*[str(out/(n+'.o')) for n in ('startup','acceptance','runtime','global_new','global_c')],'-o',str(out/'acceptance.elf')],check=True)
 print('VARIANT',name,flush=True)
 subprocess.run([qemu,'-M','mps2-an386','-nographic','-monitor','none','-serial','none','-semihosting-config','enable=on,target=native','-kernel',str(out/'acceptance.elf')],check=True,timeout=30)
 size=str(pathlib.Path(compiler).with_name('arm-none-eabi-size'))
 subprocess.run([size,str(out/'acceptance.elf')],check=True)
 manifest={'variant':name,'compiler':compiler,'qemu':qemu,'flags':flags,'elf_sha256':hashlib.sha256((out/'acceptance.elf').read_bytes()).hexdigest(),'input_sha256':{str(x):hashlib.sha256(x.read_bytes()).hexdigest() for x in [*sources,root/'include'/header,out/'mps2.ld']}}
 (out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
 print(json.dumps(manifest),flush=True)
print('PASS all allocator variants; artifacts:',output)

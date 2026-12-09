#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Extract actual cross-compiled object sizes without executing target code."""
import argparse,pathlib,subprocess,struct,json,hashlib,tempfile
p=argparse.ArgumentParser();p.add_argument('--compiler',required=True);p.add_argument('--objcopy',required=True);p.add_argument('--output',type=pathlib.Path,required=True);a=p.parse_args();root=pathlib.Path(__file__).resolve().parent.parent
work=pathlib.Path(tempfile.mkdtemp(prefix='mnemosyne-footprint-'));obj=work/'sizes.o';binary=work/'sizes.bin'
command=[a.compiler,'-std=c++20','-mcpu=cortex-m4','-mthumb','-Os','-fno-exceptions','-fno-rtti','-I'+str(root/'include'),'-c',str(root/'tests/allocator_footprint.cpp'),'-o',str(obj)]
subprocess.run(command,check=True);subprocess.run([a.objcopy,'-O','binary','--only-section=.rodata',str(obj),str(binary)],check=True)
raw=binary.read_bytes();assert len(raw)==9*7*4,len(raw)
keys=['capacity','external_first_fit_control','compact_control','compact_header','tlsf_S4_control','tlsf_S16_control','tlsf_header']
rows=[dict(zip(keys,struct.unpack_from('<7I',raw,i*28))) for i in range(9)]
result={'revision':subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip(),'compiler':subprocess.check_output([a.compiler,'--version'],text=True).splitlines()[0],'command':command,'object_sha256':hashlib.sha256(obj.read_bytes()).hexdigest(),'rows':rows}
a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

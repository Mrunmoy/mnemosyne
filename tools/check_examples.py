#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Install both runtime policy packages and execute independent public-API examples."""
import argparse, json, os, pathlib, subprocess
p=argparse.ArgumentParser();p.add_argument('--build-root',type=pathlib.Path);a=p.parse_args()
root=pathlib.Path(__file__).resolve().parent.parent
base=(a.build_root or root/'build/examples').resolve();results=[]
for policy in ['throwing','noexcept']:
    package=base/policy/'package';stage=base/policy/'install';consumer=base/policy/'consumer'
    flags=['-DMNEMOSYNE_GLOBAL_NEW='+('ON' if policy=='throwing' else 'OFF'),'-DMNEMOSYNE_GLOBAL_NEW_NOEXCEPT='+('ON' if policy=='noexcept' else 'OFF')]
    commands=[['cmake','-S',str(root),'-B',str(package),'-GNinja','-DCMAKE_BUILD_TYPE=Release','-DMNEMOSYNE_BUILD_TESTS=OFF','-DMNEMOSYNE_BUILD_EXAMPLES=OFF','-DMNEMOSYNE_GLOBAL_C=ON',*flags],['cmake','--build',str(package),'--parallel',os.environ.get('MNEMOSYNE_JOBS','2')],['cmake','--install',str(package),'--prefix',str(stage)],['cmake','-S',str(root/'examples'),'-B',str(consumer),'-GNinja','-DCMAKE_BUILD_TYPE=Release',f'-DCMAKE_PREFIX_PATH={stage}'],['cmake','--build',str(consumer),'--parallel',os.environ.get('MNEMOSYNE_JOBS','2')],['ctest','--test-dir',str(consumer),'--output-on-failure']]
    for cmd in commands:subprocess.run(cmd,check=True)
    results.append({'policy':policy,'commands':commands,'passed':True})
(base/'results.json').write_text(json.dumps(results,indent=2)+'\n')

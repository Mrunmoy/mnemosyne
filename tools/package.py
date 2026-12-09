#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Package only a committed snapshot; test independently extracted installed consumers."""
import argparse
import datetime
import hashlib
import json
import os
import platform
import shlex
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile

p=argparse.ArgumentParser()
p.add_argument('--arm',action='store_true',help='Also package and execute installed Cortex-M4 archives; requires ARM_CXX/QEMU_ARM')
p.add_argument('--revision',default='HEAD')
p.add_argument('--version',default='0.1.0')
p.add_argument('--output',type=Path,default=Path('dist/v0.1.0'))
a=p.parse_args()
version=a.version.removeprefix('v')
if not re.fullmatch(r'\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?',version):raise SystemExit('invalid release version')
repo=Path(__file__).resolve().parent.parent
revision=subprocess.check_output(['git','-C',str(repo),'rev-parse','--verify',a.revision+'^{commit}'],text=True).strip()
out=a.output.resolve()
if out.exists() and any(out.iterdir()):raise SystemExit('output directory must be empty')
out.mkdir(parents=True,exist_ok=True)
platform_tag=platform.system().lower()+'-'+platform.machine()
work=Path(tempfile.mkdtemp(prefix='mnemosyne-package-'))
source=work/'source';source.mkdir()
source_archive=out/f'mnemosyne-{version}-source.tar.gz'
if source_archive.exists():raise SystemExit('refusing to overwrite existing package')
subprocess.run(['git','-C',str(repo),'archive','--format=tar.gz',f'--prefix=mnemosyne-{version}/',f'--output={source_archive}',revision],check=True)
subprocess.run(['tar','-xf',str(source_archive),'--strip-components=1','-C',str(source)],check=True)
source_zip=out/f'mnemosyne-{version}-source.zip'
subprocess.run(['git','-C',str(repo),'archive','--format=zip',f'--prefix=mnemosyne-{version}/',f'--output={source_zip}',revision],check=True)
build=work/'build';stage=work/f'mnemosyne-{version}-{platform_tag}'
subprocess.run(['cmake','-S',str(source),'-B',str(build),'-G','Ninja','-DCMAKE_BUILD_TYPE=MinSizeRel',f'-DMNEMOSYNE_PACKAGE_VERSION={version.split("-",1)[0]}','-DMNEMOSYNE_GLOBAL_NEW=ON','-DMNEMOSYNE_GLOBAL_C=ON'],check=True)
subprocess.run(['cmake','--build',str(build),'--parallel',os.environ.get('MNEMOSYNE_JOBS','2')],check=True)
subprocess.run(['ctest','--test-dir',str(build),'--output-on-failure'],check=True)
subprocess.run(['cmake','--install',str(build),'--prefix',str(stage)],check=True)
shutil.copytree(source/'examples',stage/'examples')
shutil.copytree(source/'reports',stage/'share/doc/mnemosyne/reports')
provenance={'source_commit':revision,'version':version,'created_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'host':subprocess.check_output(['uname','-m'],text=True).strip(),'compiler':subprocess.check_output(shlex.split(os.environ.get('CXX','g++'))+['--version'],text=True).splitlines()[0],'build_type':'MinSizeRel','runtime_global_new':True,'runtime_global_c':True,'remote_publication':False}
(stage/'provenance.json').write_text(json.dumps(provenance,indent=2)+'\n')
files=[]
for file in sorted(stage.rglob('*')):
 if file.is_file():files.append({'path':str(file.relative_to(stage)),'sha256':hashlib.sha256(file.read_bytes()).hexdigest(),'bytes':file.stat().st_size})
sbom={'format':'Mnemosyne artifact inventory v1','source_commit':revision,'license':'MIT','files':files,'external_build_dependencies':['C++20 toolchain','CMake','Ninja'],'third_party_notice':'share/doc/mnemosyne/THIRD_PARTY.md'}
(stage/'sbom.json').write_text(json.dumps(sbom,indent=2)+'\n')
archive=out/f'mnemosyne-{version}-{platform_tag}.tar.gz'
with tarfile.open(archive,'w:gz') as bundle:bundle.add(stage,arcname=stage.name)
extracted=work/'extracted';extracted.mkdir()
subprocess.run(['tar','-xf',str(archive),'-C',str(extracted)],check=True)
installed=extracted/stage.name
consumers=[]
for kind in ('pool','heap','pmr','runtime'):
 consumer=work/f'consumer-{kind}'
 subprocess.run(['cmake','-S',str(installed/'examples/consumer'),'-B',str(consumer),'-G','Ninja',f'-DCMAKE_PREFIX_PATH={installed}',f'-DMNEMOSYNE_CONSUMER_KIND={kind}'],check=True)
 subprocess.run(['cmake','--build',str(consumer),'--parallel','2'],check=True)
 subprocess.run([str(consumer/'consumer')],check=True)
 if kind=='pool':
  symbols=subprocess.check_output(['nm','-C',str(consumer/'consumer')],text=True)
  if any(name in symbols for name in ('first_fit_heap','tlsf_bounded','mnemosyne::runtime')):raise SystemExit('pool linked an unrelated allocator')
 consumers.append(kind)
# Exercise the complete independently built example suite from the extracted package.
example_results=[]
def run_examples(prefix, name):
 consumer=work/('examples-'+name)
 subprocess.run(['cmake','-S',str(prefix/'examples'),'-B',str(consumer),'-G','Ninja',f'-DCMAKE_PREFIX_PATH={prefix}','-DCMAKE_BUILD_TYPE=Release'],check=True)
 subprocess.run(['cmake','--build',str(consumer),'--parallel','2'],check=True)
 subprocess.run(['ctest','--test-dir',str(consumer),'--output-on-failure'],check=True)
 example_results.append(name)
run_examples(installed,'throwing')

def extra_archive(prefix, suffix, policy):
 shutil.copytree(source/'examples',prefix/'examples',dirs_exist_ok=True)
 shutil.copytree(source/'reports',prefix/'share/doc/mnemosyne/reports',dirs_exist_ok=True)
 metadata=dict(provenance, runtime_global_new=False, runtime_policy=policy, target=suffix)
 if suffix.startswith('arm-'):
  metadata.update(compiler=subprocess.check_output([os.environ.get('ARM_CXX','arm-none-eabi-g++'),'--version'],text=True).splitlines()[0],build_type='Os Cortex-M4 soft-float')
 (prefix/'provenance.json').write_text(json.dumps(metadata,indent=2)+'\n')
 inventory=[{'path':str(f.relative_to(prefix)),'sha256':hashlib.sha256(f.read_bytes()).hexdigest(),'bytes':f.stat().st_size} for f in sorted(prefix.rglob('*')) if f.is_file() and f.name!='sbom.json']
 (prefix/'sbom.json').write_text(json.dumps(dict(sbom,files=inventory),indent=2)+'\n')
 archive=out/f'mnemosyne-{version}-{suffix}.tar.gz'
 with tarfile.open(archive,'w:gz') as bundle:bundle.add(prefix,arcname=prefix.name)
 unpack=work/('extracted-'+suffix);unpack.mkdir()
 subprocess.run(['tar','-xf',str(archive),'-C',str(unpack)],check=True)
 return unpack/prefix.name

noexcept_stage=work/f'mnemosyne-{version}-{platform_tag}-noexcept'
noexcept_build=work/'build-noexcept'
subprocess.run(['cmake','-S',str(source),'-B',str(noexcept_build),'-GNinja','-DCMAKE_BUILD_TYPE=MinSizeRel',f'-DMNEMOSYNE_PACKAGE_VERSION={version.split("-",1)[0]}','-DMNEMOSYNE_BUILD_TESTS=OFF','-DMNEMOSYNE_GLOBAL_NEW=OFF','-DMNEMOSYNE_GLOBAL_NEW_NOEXCEPT=ON','-DMNEMOSYNE_GLOBAL_C=ON'],check=True)
subprocess.run(['cmake','--build',str(noexcept_build),'--parallel','2'],check=True)
subprocess.run(['cmake','--install',str(noexcept_build),'--prefix',str(noexcept_stage)],check=True)
noexcept_installed=extra_archive(noexcept_stage,platform_tag+'-noexcept','noexcept')
run_examples(noexcept_installed,'noexcept')
if a.arm:
 arm_output=work/'arm-package'
 arm_env=dict(os.environ,MNEMOSYNE_SOURCE_ROOT=str(source),ARM_BUILD_DIR=str(arm_output),ARM_BOARD='mps2-an386',MNEMOSYNE_PACKAGE_VERSION=version.split('-',1)[0])
 subprocess.run(['bash',str(source/'tools/build.sh'),'consume','--arm'],env=arm_env,check=True)
 arm_stage=work/f'mnemosyne-{version}-arm-cortex-m4-noexcept'
 shutil.copytree(arm_output/'install',arm_stage)
 arm_installed=extra_archive(arm_stage,'arm-cortex-m4-noexcept','noexcept')
 arm_env.update(MNEMOSYNE_INSTALLED_PREFIX=str(arm_installed),ARM_BUILD_DIR=str(work/'arm-extracted-consumer'))
 subprocess.run(['bash',str(source/'tools/build.sh'),'consume','--arm'],env=arm_env,check=True)
 example_results.append('arm-extracted-noexcept')
validation={'source_commit':revision,'consumers_passed':consumers,'focused_example_packages_passed':example_results,'extracted_package':str(installed),'pool_selective_linking':'passed','package_work_directory':str(work)}
(out/'package-validation.json').write_text(json.dumps(validation,indent=2)+'\n')
(out/'provenance.json').write_text(json.dumps(provenance,indent=2)+'\n')
(out/'SHA256SUMS').write_text(''.join(f'{hashlib.sha256(file.read_bytes()).hexdigest()}  {file.name}\n' for file in sorted(out.iterdir()) if file.is_file() and file.name!='SHA256SUMS'))
print(json.dumps(validation,indent=2))

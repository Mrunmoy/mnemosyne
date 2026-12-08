#!/usr/bin/env python3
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
p.add_argument('--revision',default='HEAD')
p.add_argument('--version',default='0.1.0')
p.add_argument('--output',type=Path,default=Path('dist'))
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
validation={'source_commit':revision,'consumers_passed':consumers,'extracted_package':str(installed),'pool_selective_linking':'passed','package_work_directory':str(work)}
(out/'package-validation.json').write_text(json.dumps(validation,indent=2)+'\n')
(out/'provenance.json').write_text(json.dumps(provenance,indent=2)+'\n')
(out/'SHA256SUMS').write_text(''.join(f'{hashlib.sha256(file.read_bytes()).hexdigest()}  {file.name}\n' for file in sorted(out.iterdir()) if file.is_file() and file.name!='SHA256SUMS'))
print(json.dumps(validation,indent=2))

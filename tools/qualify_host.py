#!/usr/bin/env python3
"""Run isolated host configurations and record exact commands and source revision."""
import argparse,hashlib,json,os,pathlib,subprocess,time
p=argparse.ArgumentParser();p.add_argument('--output',type=pathlib.Path,required=True);p.add_argument('--build-root',type=pathlib.Path,required=True);a=p.parse_args()
root=pathlib.Path(__file__).resolve().parent.parent;a.output.mkdir(parents=True,exist_ok=True)
revision=subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip()
results=[]
configs=[('gcc-debug','g++','Debug',False,False),('gcc-release','g++','Release',False,False),('gcc-size','g++','MinSizeRel',False,False),('clang-debug','/usr/bin/clang++','Debug',False,False),('clang-release','/usr/bin/clang++','Release',False,False),('sanitizers','g++','Debug',True,False),('noexcept','g++','Release',False,True)]
for name,compiler,mode,sanitize,noexcept in configs:
 build=a.build_root/name
 flags=['-DMNEMOSYNE_GLOBAL_C='+('OFF' if sanitize else 'ON'),'-DMNEMOSYNE_GLOBAL_NEW='+('OFF' if sanitize or noexcept else 'ON'),'-DMNEMOSYNE_GLOBAL_NEW_NOEXCEPT='+('ON' if noexcept else 'OFF'),'-DMNEMOSYNE_SANITIZE='+('ON' if sanitize else 'OFF')]
 if 'clang' in name and pathlib.Path('/usr/include/c++/11').exists():flags+=['-DCMAKE_CXX_FLAGS=-isystem /usr/include/c++/11 -isystem /usr/include/x86_64-linux-gnu/c++/11','-DCMAKE_EXE_LINKER_FLAGS=-L/usr/lib/gcc/x86_64-linux-gnu/11']
 commands=[['cmake','-S',str(root),'-B',str(build),'-G','Ninja',f'-DCMAKE_CXX_COMPILER={compiler}',f'-DCMAKE_BUILD_TYPE={mode}',*flags],['cmake','--build',str(build),'--parallel','2'],['ctest','--test-dir',str(build),'--output-on-failure','--timeout','180','-j2']]
 started=time.monotonic();status=0
 with (a.output/(name+'.log')).open('w') as log:
  for command in commands:
   log.write(json.dumps(command)+'\n');log.flush()
   env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0')
   status=subprocess.run(command,cwd=root,stdout=log,stderr=subprocess.STDOUT,env=env).returncode
   if status:break
 results.append({'name':name,'revision':revision,'commands':commands,'returncode':status,'seconds':time.monotonic()-started,'log_sha256':hashlib.sha256((a.output/(name+'.log')).read_bytes()).hexdigest()})
 (a.output/'host-matrix.json').write_text(json.dumps(results,indent=2)+'\n')
 print(name,'PASS' if status==0 else 'FAIL',flush=True)
 if status:raise SystemExit(status)

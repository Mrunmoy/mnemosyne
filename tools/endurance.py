#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Wall-clock campaign runner. Build an immutable source snapshot before invoking."""
import argparse,hashlib,json,pathlib,subprocess,time
p=argparse.ArgumentParser()
p.add_argument('binary');p.add_argument('--seconds',type=float,default=3600)
p.add_argument('--operations',type=int,default=1000000);p.add_argument('--seed',type=int,default=1984)
p.add_argument('--output',default='endurance.jsonl');a=p.parse_args()
binary=pathlib.Path(a.binary).resolve();digest=hashlib.sha256(binary.read_bytes()).hexdigest()
start=time.monotonic();runs=0
with open(a.output,'w') as log:
 log.write(json.dumps({'binary':str(binary),'sha256':digest,'requested_seconds':a.seconds,'start_unix':time.time()})+'\n');log.flush()
 while time.monotonic()-start<a.seconds:
  if hashlib.sha256(binary.read_bytes()).hexdigest()!=digest: raise RuntimeError('binary changed')
  result=subprocess.run([str(binary),str(a.operations),str(a.seed+runs)],capture_output=True,text=True)
  log.write(json.dumps({'run':runs,'elapsed':time.monotonic()-start,'returncode':result.returncode,'output':result.stdout,'stderr':result.stderr})+'\n');log.flush()
  if result.returncode: raise SystemExit(result.returncode)
  runs+=1
 log.write(json.dumps({'completed_runs':runs,'actual_seconds':time.monotonic()-start})+'\n')

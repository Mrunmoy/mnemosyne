#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Compile-time rejection checks for unsupported TLSF configurations."""
import argparse,pathlib,subprocess,tempfile
p=argparse.ArgumentParser();p.add_argument('--compiler',default='g++');a=p.parse_args()
root=pathlib.Path(__file__).resolve().parent.parent
cases={'zero_limit':'false,0,4','non_power_subdivisions':'false,4096,3','oversized_subdivisions':'false,4096,32','zero_minimum':'false,4096,4,0','minimum_exceeds_capacity':'false,4096,4,4096','invalid_alignment':'false,4096,4,1,3','under_aligned_header':'false,4096,4,1,1'}
with tempfile.TemporaryDirectory(prefix='mnemosyne-config-rejection-') as temp:
 for name,arguments in cases.items():
  source=pathlib.Path(temp)/(name+'.cpp');source.write_text('#include <mnemosyne/tlsf_bounded.hpp>\nmnemosyne::tlsf_bounded<'+arguments+'> rejected;\n')
  result=subprocess.run([a.compiler,'-std=c++20','-I'+str(root/'include'),'-c',str(source),'-o',str(pathlib.Path(temp)/(name+'.o'))],capture_output=True,text=True)
  if result.returncode==0 or 'static assertion failed' not in result.stderr:raise SystemExit('configuration did not fail its static assertion: '+name+'\n'+result.stderr)
  print('PASS rejected',name)

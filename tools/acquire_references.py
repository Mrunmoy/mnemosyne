#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Acquire publicly accessible sources privately and record exact content hashes."""
import argparse, hashlib, json, pathlib, urllib.request
p=argparse.ArgumentParser()
p.add_argument('--output',default='reference-cache')
a=p.parse_args(); root=pathlib.Path(a.output); root.mkdir(parents=True,exist_ok=True)
sources={
 'cxx20-n4861':'https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2020/n4861.pdf',
 'tlsf-implementation-paper':'https://www.wide-dot.com/tlsf/paper/spe_2008.pdf',
 'tlsf-york-bibliography':'https://www.cs.york.ac.uk/rts/publications/Masmano2008.html',
 'tlsf-authors':'https://www.gii.upv.es/tlsf/',
 'posix-memalign':'https://pubs.opengroup.org/onlinepubs/9799919799/functions/posix_memalign.html',
 'gnu-ld':'https://sourceware.org/binutils/docs/ld/Output-Section-Type.html',
}
manifest=[]
for name,url in sources.items():
 record={'name':name,'url':url}
 try:
  with urllib.request.urlopen(url,timeout=20) as response: data=response.read()
  (root/name).write_bytes(data)
  record.update(sha256=hashlib.sha256(data).hexdigest(),bytes=len(data),status='acquired')
 except Exception as exc: record.update(status='unavailable',reason=str(exc))
 manifest.append(record)
(root/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(json.dumps(manifest,indent=2))

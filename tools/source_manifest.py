#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
import hashlib,json,pathlib
root=pathlib.Path(__file__).resolve().parent.parent
paths=[]
for directory in ('include','src','tests','tools','examples','cmake'):
 paths.extend(p for p in (root/directory).rglob('*') if p.is_file())
paths.extend(root/p for p in ('CMakeLists.txt','CMakePresets.json'))
print(json.dumps({str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)},indent=2))

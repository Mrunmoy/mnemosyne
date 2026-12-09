#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Verify local release hashes, provenance, version consistency and source ZIP."""
import hashlib,json,pathlib,sys,zipfile,tarfile
root=pathlib.Path(sys.argv[1]).resolve()
for line in (root/'SHA256SUMS').read_text().splitlines():
    digest,name=line.split('  ',1)
    if pathlib.Path(name).name != name:raise SystemExit('Checksum must name a file in the package directory')
    if hashlib.sha256((root/name).read_bytes()).hexdigest()!=digest:raise SystemExit('Checksum mismatch: '+name)
provenance=json.loads((root/'provenance.json').read_text());validation=json.loads((root/'package-validation.json').read_text())
if provenance['source_commit']!=validation['source_commit']:raise SystemExit('Validation/provenance revision mismatch')
for file in root.glob('*source.zip'):
    with zipfile.ZipFile(file) as archive:
        if archive.testzip() or archive.comment.decode().strip()!=provenance['source_commit']:raise SystemExit('Source ZIP integrity/provenance mismatch')
        if any('/build/' in n or '/.git/' in n or n.endswith(('.o','.a','.elf')) for n in archive.namelist()):raise SystemExit('Build output in source archive')
for file in root.glob('*.tar.gz'):
    if file.name.endswith('-source.tar.gz'):continue
    with tarfile.open(file) as archive:
        names=archive.getnames();inventory=next((n for n in names if n.endswith('/sbom.json')),None)
        if not inventory:raise SystemExit('Missing package inventory')
        prefix=inventory.rsplit('/',1)[0]
        sbom=json.load(archive.extractfile(inventory))
        for item in sbom['files']:
            data=archive.extractfile(prefix+'/'+item['path']).read()
            if hashlib.sha256(data).hexdigest()!=item['sha256']:raise SystemExit('Inventory mismatch')
print('PASS checksums, provenance, source ZIP and installed package inventory')

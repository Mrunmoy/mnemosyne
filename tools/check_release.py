#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Mrunmoy <mrunmoy@gmail.com>
"""Verify local release hashes, provenance, version consistency and source ZIP."""
import hashlib,json,pathlib,sys,zipfile,tarfile
root=pathlib.Path(sys.argv[1]).resolve()
private_names={'recovery-verification.txt','recovery-restore.txt','active-campaigns.json','WORK_STATUS.md'}
def public_path(name):
    p=pathlib.PurePosixPath(name)
    return not (p.name in private_names or p.suffix=='.bundle' or any(x in p.parts for x in ('.git','reference-cache','publication-private')))
checksums={}

for line in (root/'SHA256SUMS').read_text().splitlines():
    digest,name=line.split('  ',1)
    if name in checksums:raise SystemExit('Duplicate checksum entry')
    checksums[name]=digest
    if pathlib.Path(name).name != name:raise SystemExit('Checksum must name a file in the package directory')
    if hashlib.sha256((root/name).read_bytes()).hexdigest()!=digest:raise SystemExit('Checksum mismatch: '+name)
if set(checksums)!={p.name for p in root.iterdir() if p.is_file() and p.name!='SHA256SUMS'}:raise SystemExit('Checksum inventory incomplete')
provenance=json.loads((root/'provenance.json').read_text());validation=json.loads((root/'package-validation.json').read_text())
if provenance['source_commit']!=validation['source_commit']:raise SystemExit('Validation/provenance revision mismatch')
for file in root.glob('*source.zip'):
    with zipfile.ZipFile(file) as archive:
        if not all(public_path(n) for n in archive.namelist()):raise SystemExit('Private artifact in source ZIP')
        if archive.testzip() or archive.comment.decode().strip()!=provenance['source_commit']:raise SystemExit('Source ZIP integrity/provenance mismatch')
        if any('/build/' in n or '/.git/' in n or n.endswith(('.o','.a','.elf')) for n in archive.namelist()):raise SystemExit('Build output in source archive')
for file in root.glob('*.tar.gz'):
    with tarfile.open(file) as archive:
        names=archive.getnames()
        if file.name.endswith('-source.tar.gz'):
            if archive.pax_headers.get('comment')!=provenance['source_commit'] or not all(public_path(n) for n in names):raise SystemExit('Source TAR integrity/provenance mismatch')
            if any('/build/' in n or n.endswith(('.o','.a','.elf')) for n in names):raise SystemExit('Build output in source TAR')
            continue
        if not all(public_path(n) for n in names):raise SystemExit('Private artifact in binary package')
        metadata=json.load(archive.extractfile(next(n for n in names if n.endswith('/provenance.json'))))
        if metadata['source_commit']!=provenance['source_commit'] or metadata['version']!=provenance['version']:raise SystemExit('Package provenance mismatch')
        config=archive.extractfile(next(n for n in names if n.endswith('/mnemosyneConfigVersion.cmake'))).read().decode()
        if 'set(PACKAGE_VERSION "'+provenance['version'].split('-',1)[0]+'")' not in config:raise SystemExit('CMake version mismatch')
        inventory=next((n for n in names if n.endswith('/sbom.json')),None)
        if not inventory:raise SystemExit('Missing package inventory')
        prefix=inventory.rsplit('/',1)[0]
        sbom=json.load(archive.extractfile(inventory))
        for item in sbom['files']:
            data=archive.extractfile(prefix+'/'+item['path']).read()
            if hashlib.sha256(data).hexdigest()!=item['sha256']:raise SystemExit('Inventory mismatch')
print('PASS checksums, provenance, source ZIP and installed package inventory')

# SPDX-License-Identifier: Apache-2.0
"""Offline, deterministic, allowlist-only source export. Never uses Git or a remote."""
import hashlib
import io
from pathlib import Path, PurePosixPath
import re
import zipfile

ROOT = Path(__file__).resolve().parents[1]
LIST = 'SOURCE_FILES.txt'
PREFIX = 'lx-device-kit/'
MEDIA = 'vectors/ten-seconds.opus'
MEDIA_SHA = '2b30e9cc0f4baded36fb56dcd4fb8e095d9379f602f972d27a7d05a7a8cb6b67'
REQUIRED = {LIST, 'README.md', 'CHANGELOG.md', 'AGENTS.md', 'CLAUDE.md', 'LICENSE', 'THIRD_PARTY.md',
            'SECURITY.md', 'kit.py', MEDIA, 'tools/review.py', 'protocol/profile.json',
            'protocol/cases.json', 'protocol/lx.cddl', 'docs/PROTOCOL.md', 'docs/START.md',
            'docs/PORTING.md', 'docs/TESTING.md'}
DIRS = {'bench','core','dart','docs','examples','protocol','reference','tests','tools','vectors'}
SKIP = {'node_modules','build','cache','__pycache__','managed_components','out','dist'}
BAD = re.compile(
    r'/[Uu]sers/[^/\s]+/|/[h]ome/[^/\s]+/|[A-Za-z]:\\Users\\|'
    r'(?i:\b(?:[0-9a-f]{2}:){5}[0-9a-f]{2}\b)|'
    r'(?m:^-----BEGIN [A-Z0-9 ]*(?:PRIVATE KEY|CERTIFICATE)-----\s*$)|'
    r'(?i:https?://[^/\s]+:[^/\s]+@)|'
    r'(?i:(?:gh[pousr]_|github_pat_|sk-[a-z]+-)[A-Za-z0-9_-]{23,})|'
    r'\b[A-Za-z0-9._%+-]+@[a-z0-9.-]+\.[A-Za-z]{2,}\b')


def allowed(root):
    file=root/LIST
    if file.is_symlink() or not file.is_file() or not 0<file.stat().st_size<=32768:
        raise ValueError('Invalid source allowlist')
    rows=file.read_text(encoding='utf-8').splitlines()
    if (rows!=sorted(set(rows)) or len(set(r.lower() for r in rows))!=len(rows)
            or not REQUIRED.issubset(rows) or len(rows)>512):
        raise ValueError('Incomplete, duplicate or unordered source allowlist')
    for row in rows:
        parts=row.split('/')
        if (row!='.gitignore' and not all(re.fullmatch(r'[a-zA-Z0-9_-][a-zA-Z0-9_.-]*',p)
                                           and not p.endswith('.') for p in parts)):
            raise ValueError('Unsafe source name')
        if (len(parts)>1 and parts[0] not in DIRS) or set(parts)&SKIP:
            raise ValueError('Unexpected directory in source list')
        valid=(row in REQUIRED or row=='.gitignore' or
               (len(parts)>1 and (PurePosixPath(row).suffix in {
                   '.c','.h','.cpp','.py','.dart','.md','.json','.cddl','.css','.html',
                   '.mjs','.cjs','.yaml','.svg','.csv','.txt'} or
                   row in {'dart/pubspec.lock','examples/esp32s3/main/Kconfig.projbuild'} or
                   re.fullmatch(r'examples/esp32s3/sdkconfig\.(defaults|arduino|pdm|button|live)',row))))
        if not valid:
            raise ValueError('Unsupported file in source list: '+row)
    return rows


def read(root,row):
    file=root
    for part in row.split('/'):
        file=file/part
        if file.is_symlink():
            raise ValueError('Linked source: '+row)
    if not file.is_file() or file.stat().st_size>1024*1024:
        raise ValueError('Missing or oversized source: '+row)
    content=file.read_bytes()
    if len(content)>1024*1024:
        raise ValueError('Unexpected size: '+row)
    if row==MEDIA:
        if hashlib.sha256(content).hexdigest()!=MEDIA_SHA:
            raise ValueError('Unexpected audio')
    else:
        try:
            text=content.decode('utf-8')
        except UnicodeError:
            raise ValueError('Non-text source: '+row) from None
        if '\0' in text or BAD.search(text):
            raise ValueError('Possible private data in '+row)
    return content


def export(target,root=ROOT):
    rows=allowed(root)
    if target.suffix!='.zip':
        raise ValueError('Choose a new .zip file')
    raw=io.BytesIO()
    digest=[]
    total=0
    with zipfile.ZipFile(raw,'w',compression=zipfile.ZIP_DEFLATED) as z:
        def add(path,data):
            meta=zipfile.ZipInfo(PREFIX+path,date_time=(2026,1,1,0,0,0))
            meta.create_system=3
            meta.external_attr=(0o100755 if path=='kit.py' else 0o100644)<<16
            z.writestr(meta,data,compress_type=zipfile.ZIP_DEFLATED,compresslevel=9)
        for row in rows:
            content=read(root,row)
            total+=len(content)
            if total>16*1024*1024:
                raise ValueError('Review bundle too large')
            add(row,content)
            digest.append(hashlib.sha256(content).hexdigest()+'  '+row+'\n')
        add('SHA256SUMS',''.join(digest).encode('ascii'))
    target.parent.mkdir(exist_ok=True,parents=True)
    data=raw.getvalue()
    with target.open('xb') as out:
        out.write(data)
    return len(rows),hashlib.sha256(data).hexdigest()


def build(target):
    count,digest=export(target)
    print('LX Device Kit ·',count,'source files · SHA-256',digest)

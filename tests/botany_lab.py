#!/usr/bin/env python3
"""Build a standalone private Win32 flower-coverage fixture.

python3 -I -B tests/botany_lab.py NEW_LAB SOURCE_LAB [--header PATH]
(cd NEW_LAB && bash run.sh botany.exe)
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import shutil
import subprocess

HERE = Path(__file__).resolve().parent
SHADER = '6ee815b7.vs'
VS_SHA = 'd3f68aeab691fc15aec2cf0f4655c77bb337f8e85d56171bb98746481efa9522'


def build(lab, source, header):
    if (lab.exists() or lab.is_relative_to(HERE.parent) or lab.is_relative_to(source)
            or (lab.parent / 'ACBSP.exe').exists()):
        raise ValueError('Use a new private lab outside the project, input lab and game')
    shader = source / SHADER
    if shader.is_symlink() or shader.stat().st_size != 1852:
        raise ValueError('Expected the original local 6ee815b7.vs')
    inputs = {SHADER:shader.read_bytes(), 'dressing.h':header.read_bytes(),
              'botany_gpu.c':(HERE/'botany_gpu.c').read_bytes(),
              'botany_lab.py':Path(__file__).read_bytes()}
    if sha256(inputs[SHADER]).hexdigest() != VS_SHA:
        raise ValueError('Unexpected grass vertex shader')
    if b'ndFork(' not in inputs['dressing.h']:
        raise ValueError('Requires the 14-strip flower with ndFork and side stems')
    lab.mkdir(mode=0o700)
    for name, data in inputs.items():
        (lab / name).write_bytes(data)
    subprocess.run(['i686-w64-mingw32-gcc','-std=c11','-O2','-msse2','-mfpmath=sse',
                    '-Wall','-Wextra','-Werror','-static','-Wl,--no-insert-timestamp',
                    'botany_gpu.c','-o','botany.exe','-ld3d9','-luser32'],cwd=lab,check=True)
    inputs['botany.exe'] = (lab/'botany.exe').read_bytes()
    checksums = {n:sha256(data).hexdigest() for n,data in inputs.items()}
    for name, digest in checksums.items():
        if sha256((lab / name).read_bytes()).hexdigest() != digest:
            raise ValueError('Private lab input changed: '+name)
    manifest = {'schema':1, 'sha256':checksums}
    (lab/'botany-inputs.json').write_text(json.dumps(manifest,indent=2,sort_keys=True)+'\n')
    for name in ('run.sh','launch.sh'):
        shutil.copyfile(HERE / name, lab / name)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('lab', type=Path)
    parser.add_argument('source_lab', type=Path)
    parser.add_argument('--header',type=Path,default=HERE.parent/'next/dressing/dressing.h')
    args = parser.parse_args()
    build(args.lab.resolve(), args.source_lab.resolve(strict=True), args.header.resolve(strict=True))

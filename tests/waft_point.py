#!/usr/bin/env python3
"""Build a private, reproducible D3D9 particle-motion readback fixture.

python3 -I -B tests/waft_point.py NEW_LAB [--light-dir NEXT_LIGHT]
    [--holdout] [--start-ms N]
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from waft_gpu import once


def fixture():
    src = (HERE / 'atmos.c').read_text()
    src = once(src, '#include <stdlib.h>', '''#include <stdlib.h>
#include <string.h>
#include <math.h>
static unsigned sim_ms=37000;
static void check_stream(UINT,const void *,UINT);''')
    src = once(src, '++draws;', 'check_stream(count,v,stride); ++draws;')
    src = once(src, '#define GetTickCount() 37000u', '#define GetTickCount() sim_ms')
    src = once(src, '#include "../next/light/waft.h"', '#include "waft.h"')
    src = once(src, 'int main(void) {', '#include "waft_point.c"\nint main(void) {')
    src = once(src, 'atmos-test.txt', 'point-test.txt')
    return once(src, 'check_scene(mode);', 'check_scene(mode);\n    points();')


def build(lab, light, holdout, start):
    names = ('waft.h', 'waft_math.h', 'waft_code.h')
    if not light.is_dir() or any(not (light / n).is_file() for n in names):
        raise ValueError('Expected waft.h, waft_math.h and waft_code.h in --light-dir')
    if lab.is_relative_to(HERE.parent) or lab.is_relative_to(light) or lab.exists() or (
            lab.parent / 'ACBSP.exe').exists():
        raise ValueError('Use a new private lab outside the project, input tree and game')
    lab.mkdir(mode=0o700)
    # Copy only the three supplied headers. This deliberately does not recompile
    # or patch the shader or change the vertex producer between wall modes.
    with tempfile.TemporaryDirectory(dir=lab) as tmp:
        folder = Path(tmp)
        for name in names:
            shutil.copyfile(light / name, folder / name)
        (folder / 'test.c').write_text(fixture())
        shutil.copyfile(HERE / 'waft_point.c', folder / 'waft_point.c')
        subprocess.run(['i686-w64-mingw32-gcc','-std=c11','-O2','-msse2','-mfpmath=sse',
                        '-Wall','-Wextra','-Werror','-static','-Wl,--no-insert-timestamp',
                        f'-DPOINT_HOLDOUT={int(holdout)}', f'-DPOINT_START={start}u',
                        'test.c','-o','point.exe','-ld3d9','-lgdi32','-luser32','-lm'],
                       cwd=folder, check=True)
        files = [folder / n for n in (*names,'test.c','waft_point.c','point.exe')]
        files += [HERE / n for n in ('atmos.c','waft_gpu.py','waft_point.py')]
        manifest = {'schema':1, 'holdout':holdout, 'start_ms':start,
                    'sha256':{f.name:sha256(f.read_bytes()).hexdigest() for f in files}}
        shutil.copyfile(folder / 'point.exe', lab / 'point.exe')
        (lab / 'point-inputs.json').write_text(json.dumps(manifest, indent=2, sort_keys=True)+'\n')
    for name in ('launch.sh','run.sh'):
        shutil.copyfile(HERE / name, lab / name)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('lab', type=Path)
    parser.add_argument('--light-dir', type=Path, default=HERE.parent / 'next/light')
    parser.add_argument('--holdout', action='store_true')
    parser.add_argument('--start-ms', type=int)
    args = parser.parse_args()
    base = args.start_ms if args.start_ms is not None else (51500 if args.holdout else 37000)
    if not 0 <= base <= 0xffffffff-93650-1000:
        parser.error('The last second of the last sequence must fit a DWORD millisecond clock')
    build(args.lab.resolve(), args.light_dir.resolve(strict=True), args.holdout, base)

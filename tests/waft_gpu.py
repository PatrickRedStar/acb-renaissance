#!/usr/bin/env python3
"""Compile a standalone Win32 particle readback fixture in a new lab only.

python3 -I -B tests/waft_gpu.py /path/to/new-lab [--root /path/to/Rome-Night]
"""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile


def once(text, anchor, updated):
    if text.count(anchor) != 1:
        raise ValueError(f'Check fixture anchor {anchor!r}')
    return text.replace(anchor, updated)


def main():
    here = Path(__file__).resolve().parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('lab', type=Path)
    parser.add_argument('--root', type=Path, default=here.parent)
    args = parser.parse_args()
    root = args.root.resolve(strict=True)
    lab = args.lab.resolve()
    if lab.is_relative_to(root) or lab.exists() or (lab.parent / 'ACBSP.exe').exists():
        parser.error('Use a new private lab outside the project and game')
    tests = root / 'tests'
    light = root / 'next/light'
    fixture = (tests / 'atmos.c').read_text()
    fixture = once(fixture, '#include <stdlib.h>', '''#include <stdlib.h>
#include <string.h>
static unsigned sim_ms=37000u;
static int filtered=1;
static void check_stream(unsigned,UINT,const void *,UINT);''')
    fixture = once(fixture, '++draws;', 'check_stream(draws,count,v,stride); ++draws;')
    fixture = once(fixture, '#define GetTickCount() 37000u', '#define GetTickCount() sim_ms')
    fixture = once(fixture, '#include "../next/light/waft.h"', '#include "waft.h"')
    fixture = once(fixture, 'int main(void) {', '#include "waft_gpu.c"\nint main(void) {')
    fixture = once(fixture, 'atmos-test.txt', 'swap-test.txt')
    fixture = once(fixture, 'check_scene(mode);', 'check_scene(mode);\n    swaps();')
    header = once((light/'waft.h').read_text(), 'c[j]*=gain[i];',
                  'c[j]*=(filtered ? gain[i] : 1.f);')
    lab.mkdir(mode=0o700)
    with tempfile.TemporaryDirectory(dir=lab) as tmp:
        work = Path(tmp)
        (work/'test.c').write_text(fixture)
        (work/'waft.h').write_text(header)
        for name in ('waft_math.h', 'waft_code.h'):
            shutil.copyfile(light/name, work/name)
        shutil.copyfile(here/'waft_gpu.c', work/'waft_gpu.c')
        subprocess.run(['i686-w64-mingw32-gcc', '-std=c11', '-O2', '-msse2',
                        '-mfpmath=sse', '-Wall', '-Wextra', '-Werror', '-static',
                        'test.c', '-o', lab/'swap.exe', '-ld3d9', '-lgdi32', '-luser32'],
                       cwd=work, check=True)
    for name in ('launch.sh', 'run.sh'):
        shutil.copyfile(tests/name, lab/name)


if __name__ == '__main__':
    main()

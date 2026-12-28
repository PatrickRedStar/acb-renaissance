#!/usr/bin/env python3
"""Verify the shipped probe kernel and prepare a private INTZ A/B readback lab.

    python3 -I -B tests/waft_edge.py [NEW_LAB [--holdout]]
"""
from collections import defaultdict
from hashlib import sha256
import math
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
LIGHT = HERE.parent / 'next/light'
sys.path[:0] = [str(LIGHT), str(HERE)]
import apply
import test_light
from waft_gpu import once


def shaders(folder):
    # Both programs have the exact same fragment code outside the probe offsets.
    # Pin the complete legacy output so the A/B control cannot silently change.
    current = (LIGHT / 'waft_code.h').read_text()
    if current != apply.compile_hlsl():
        raise ValueError('Rebuild waft_code.h from the current source')
    source = (LIGHT / 'waft.hlsl').read_text()
    start = source.index('    // A fixed cross')
    stop = source.index('    float sky =', start)
    old = source[:start] + '    float2 dx = float2(emitter.z,0), dy = float2(0,emitter.w);\n' + source[stop:]
    (folder / 'waft.hlsl').write_text(old)
    try:
        apply.ROOT = folder
        legacy = apply.compile_hlsl()
    finally:
        apply.ROOT = LIGHT
    if sha256(legacy.encode()).hexdigest() != '5d5bb6e7fb34f5c7b178f04333b26633c3f4946b491d1f3e9cd78a6e1f2ae6cd':
        raise ValueError('Legacy reference mismatch')
    if legacy.split('WfPixelCode')[0] != current.split('WfPixelCode')[0]:
        raise ValueError('Vertex shader changed')
    return legacy, current


def kernel(header):
    program = test_light.decode(header, 'WfPixelCode')
    assert sum(line.startswith('texldl ') for line in program) == 5
    def read(u, v, source=9, front=9):
        taps = []
        def scene(x, y):
            taps.append((x, y))
            return 1 - .1 / (source if x < .70 else front)
        rgba = test_light.execute(program, {
            'c0': [1,-.1,0,0], 'c1': [.8,.45,1/640,1/360],
            'c4': [.5,.5,.015,.025], 'c5': [1,.65,.3,6],
            'v0': [u,v,6,.22], 'vPos': [480,90,0,0]}, scene)['oC0']
        assert len(taps) == 5 and abs(taps[-1][0] - 480.5/640) < 1e-6
        assert abs(taps[-1][1] - 90.5/360) < 1e-6
        return rgba, [((x-.5)/.015, (y-.5)/.025) for x,y in taps[:4]]
    # Integrate one radial particle by its actual clear-sky shader power.
    # This tests the kernel, not the frame's true particle population.
    cloud = []
    for i in range(-10,11):
        for j in range(-10,11):
            if i*i+j*j > 100:
                continue
            u, v = i/10, j/10
            rgba, taps = read(u, v)
            falloff = max(0, 1-u*u-v*v)
            assert abs(rgba[0] - .22*falloff**2*(.5+.5*falloff)) < 1e-6
            assert rgba[3] == 0
            for n in (0,2):
                assert all(abs(a+b) < 1e-5 for a,b in zip(taps[n],taps[n+1]))
            for x, y in taps:
                assert math.hypot(x,y) <= 1.00001
                cloud.append((x,y,rgba[0]))
            if i%5 == j%5 == 0:
                assert read(u,v,source=2)[0] == [0]*4
                assert read(u,v,front=2)[0] == [0]*4
    return cloud


def peak(cloud, radius, cx, cy):
    # POINT sampling: count the light carried by each depth texel and project
    # onto a one-pixel moving edge. The epsilon breaks exact diagonal ties.
    power = defaultdict(float)
    for x,y,w in cloud:
        key = math.floor(cx+radius*x)+.5-cx, math.floor(cy+radius*y)+.5-cy
        power[key] += w
    total = sum(power.values())
    result = []
    for n in range(128):
        angle = math.pi*n/128
        a, b = math.cos(angle), math.sin(angle)
        changes = defaultdict(float)
        for (x,y),w in power.items():
            changes[math.ceil(x*a+y*b-1e-5)] += w
        result.append(max(changes.values()) / total)
    return result


def verify(headers):
    clouds = [kernel(h) for h in headers]
    for radius in (4.35, 6.27, 8.9, 9.1):
        a,b = [[v for x,y in ((0,0),(.5,.5),(.2,.7))
                for v in peak(c,radius,x,y)] for c in clouds]
        print(f'CPU radius={radius:.2f} cases={len(a)} '
              f'mean={sum(a)/len(a):.4f}->{sum(b)/len(b):.4f} '
              f'worst={max(a):.4f}->{max(b):.4f} regressions={sum(j>i+1e-6 for i,j in zip(a,b))}')
        assert max(b) < max(a) and sum(b) < sum(a)
        if radius >= 8.9:
            assert max(b) < .20 and all(j < i for i,j in zip(a,b))


def build(lab, folder, legacy, holdout):
    if lab.is_relative_to(HERE.parent) or lab.exists() or (lab.parent / 'ACBSP.exe').exists():
        raise ValueError('Use a new private lab outside the project and game')
    src = (HERE / 'atmos.c').read_text()
    src = once(src, '#include <stdlib.h>', '''#include <stdlib.h>
#include <string.h>
#include <math.h>
static unsigned sim_ms=37000;
static void check_stream(UINT,const void *,UINT);''')
    src = once(src, '++draws;', 'check_stream(count,v,stride); ++draws;')
    src = once(src, '#define GetTickCount() 37000u', '#define GetTickCount() sim_ms')
    src = once(src, '#include "../next/light/waft.h"', '#include "waft.h"')
    src = once(src, 'int main(void) {', '#include "waft_edge.c"\nint main(void) {')
    src = once(src, 'atmos-test.txt', 'edge-test.txt')
    src = once(src, 'check_scene(mode);', 'check_scene(mode);\n    edges();')
    (folder / 'test.c').write_text(src)
    control = legacy[legacy.index('static const DWORD WfPixelCode'):].replace('WfPixelCode', 'OldPixelCode')
    (folder / 'control.h').write_text(control)
    for name in ('waft.h','waft_math.h','waft_code.h'):
        shutil.copyfile(LIGHT / name, folder / name)
    shutil.copyfile(HERE / 'waft_edge.c', folder / 'waft_edge.c')
    subprocess.run(['i686-w64-mingw32-gcc','-std=c11','-O2','-msse2','-mfpmath=sse',
                    *(['-DEDGE_HOLDOUT'] if holdout else []),
                    '-Wall','-Wextra','-Werror','-static','test.c','-o','edge.exe',
                    '-ld3d9','-lgdi32','-luser32','-lm'], cwd=folder, check=True)
    lab.mkdir(mode=0o700)
    shutil.copyfile(folder / 'edge.exe', lab / 'edge.exe')
    for name in ('launch.sh','run.sh'):
        shutil.copyfile(HERE / name, lab / name)


if __name__ == '__main__':
    if not __debug__ or len(sys.argv)>3 or (len(sys.argv)==3 and sys.argv[2]!='--holdout'):
        raise SystemExit(__doc__)
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        headers = shaders(folder)
        verify(headers)
        if len(sys.argv) >= 2:
            build(Path(sys.argv[1]).resolve(), folder, headers[0], len(sys.argv)==3)

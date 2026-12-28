#!/usr/bin/env python3
"""Compare the actual CPU particle builder with its 6f57c4c radius control."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
REFERENCE = '45791698557c0c0ac40c619afd52d1f99eb9bba17ffe5d3368dbb2ae70faf071'


def headers(path):
    candidate = path.read_bytes()
    begin = b'        /* POINT_FILTER_BEGIN */\n'
    end = b'        /* POINT_FILTER_END */\n'
    if candidate.count(begin) != 1 or candidate.count(end) != 1:
        raise ValueError('expected a single marked point filter')
    prefix, block = candidate.split(begin)
    block, suffix = block.split(end)
    reference = prefix + suffix
    if hashlib.sha256(reference).hexdigest() != REFERENCE:
        raise ValueError('waft_math.h differs from 6f57c4c outside the filter')
    if not suffix.startswith(b'        static const signed char tile'):
        raise ValueError('point filter must follow culling')
    matches = re.findall(rb'const float footprint\s*=\s*(\d+\.\d+)f;', block)
    if len(matches) != 1 or not 1.75 < float(matches[0]) <= 2.15:
        raise ValueError('expected a footprint above 1.75 and at most 2.15 pixels')
    return reference, candidate, matches[0].decode('ascii')


def observe(source):
    # Compile an extra, instrumented copy of wfBuild in each translation
    # unit. The C fixture compares it byte for byte with the actual output.
    body = source[source.index('static int wfBuild('):]
    body = body.replace('wfBuild(', 'wfTrace(', 1)
    tile = '        static const signed char tile'
    return body.replace(tile, '''        points[vertices/6]=(Point){i,cx,cy,radius,rx,ry,xx,xy,yy};
''' + tile, 1)


def measure(header):
    reference, candidate, base = headers(header)
    cc = ['clang', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror',
          '-ffp-contract=off', '-fsanitize=address,undefined', '-fno-sanitize-recover=all']
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        for label, src in [('control', reference), ('actual', candidate)]:
            dst = folder / label
            dst.mkdir()
            (dst / 'waft_math.h').write_bytes(src)
            (dst / 'trace.inc').write_text(observe(src.decode('utf-8')))
            mode = '-DCONTROL' if label == 'control' else '-DPOINT_BASE=' + base + 'f'
            subprocess.run([*cc, mode, '-I', dst, '-c', HERE / 'point_energy.c',
                            '-o', folder / (label + '.o')], check=True)
        exe = folder / 'points'
        subprocess.run([*cc, folder / 'control.o', folder / 'actual.o', '-lm', '-o', exe], check=True)
        return json.loads(subprocess.check_output([exe], text=True))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--header', type=Path, default=HERE.parent / 'next/light/waft_math.h')
    args = parser.parse_args()
    print(json.dumps(measure(args.header), indent=2, allow_nan=False))

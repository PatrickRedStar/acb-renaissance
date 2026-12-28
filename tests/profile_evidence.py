#!/usr/bin/env python3
"""Measure two facade profiles on verified HD01 inputs or run the CPU self-test.

The JSON describes UV evidence, not visibility or approval for processing.
Compilation uses the production reliefpack code in this checkout on every run.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
SRC = ROOT / 'tools' / 'reliefpack'
SOURCES = ('worker.cpp', 'signal.hpp', 'bc.hpp', 'contour.hpp')

# Size and SHA-256 from the reference HD01 manifest. No texture data embedded.
FILES = {
    '99ec77c0.tex': (5592444, '4341a65f7185c9ddbbce5d73c9bc40e09a7a143bfe6acd1c1d90428a11eae802'),
    'd584afbc.tex': (11184868, '3d1892528d9c97487ae33ed33f2c74d42fc77341bf9d2029b1fe0e874db90e0d'),
    'w_99ec77c0.tex': (1398121, 'd9960527e1b4db969e24fb4e84a56944669bf6efb78769c8f123fb9e21deceda'),
    '0c66edee.tex': (2796252, '654cf0c6c7c154830ffafc750d6e2ab052fd16289232b7a4db1b6fa0b4556c77'),
    '2adde00a.tex': (2796252, '8f727b6e8dddb39be8bfd1b790fdb895a2e396d0411177ae6cdd4b252574bd35'),
    'w_0c66edee.tex': (1398121, '45fd14e440690bb5a06bde55c81265e7a8b9318c483e496baa152f7c012b568f'),
}


def digest(path):
    with path.open('rb') as source:
        return hashlib.file_digest(source, 'sha256').hexdigest()


def verify(folder):
    if folder.is_symlink() or not folder.is_dir():
        raise ValueError('Expected a local HD01 directory')
    for name, (size, sha) in FILES.items():
        p = folder / name
        if p.is_symlink() or not p.is_file() or p.stat().st_size != size or digest(p) != sha:
            raise ValueError('Unverified input ' + name)


def probe(folder):
    if folder is not None:
        verify(folder)
        folder = folder.resolve(strict=True)
    scratch = Path(tempfile.gettempdir()).resolve()
    if scratch.is_relative_to(ROOT) or (folder is not None and scratch.is_relative_to(folder)):
        raise ValueError('Set TMPDIR outside the checkout and input directory')
    sources = [HERE / 'profile_evidence.cpp', *(SRC / name for name in SOURCES)]
    before = [digest(p) for p in sources]
    with tempfile.TemporaryDirectory(dir=scratch) as tmp:
        exe = Path(tmp) / 'profile_evidence'
        compile_cmd = ['clang++', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror',
                       '-ffp-contract=off', '-I', SRC, sources[0], '-o', exe]
        build = subprocess.run(compile_cmd, capture_output=True, env=dict(os.environ, TMPDIR=tmp))
        if build.returncode:
            raise ValueError('Cannot compile the CPU fixture with the local reliefpack sources')
        if before != [digest(p) for p in sources]:
            raise ValueError('Source changed during compilation')
        run = subprocess.run([exe, folder if folder is not None else '--self-test'],
                             capture_output=True, text=True)
        if run.returncode:
            raise ValueError('CPU evidence check failed')
        rows = [json.loads(row) for row in run.stdout.splitlines()]
    if folder is not None:
        verify(folder)
        if [(r['diffuse'], r['normal']) for r in rows] != [
                ('99ec77c0', 'd584afbc'), ('0c66edee', '2adde00a')]:
            raise ValueError('Unexpected facade report')
    elif len(rows) != 1 or rows[0].get('synthetic') is not True:
        raise ValueError('Expected the synthetic report')
    return rows


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument('gfx_hd', type=Path, nargs='?', help='HD01 directory matching the reference manifest')
    mode.add_argument('--self-test', action='store_true', help='use analytic grids without reading HD01 files')
    args = cli.parse_args()
    try:
        report = probe(args.gfx_hd)
    except OSError:
        cli.error('Cannot open a required local file or run clang++')
    except ValueError as exc:
        cli.error(str(exc))
    print(json.dumps(report, allow_nan=False, indent=2))


if __name__ == '__main__':
    main()

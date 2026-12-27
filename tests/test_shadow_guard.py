#!/usr/bin/env python3
"""CPU-only y9 guard test. Accept a built gfx directory, sun.h, or '-' for stdin."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile


HERE = Path(__file__).resolve().parent
DEFAULT = HERE.parent / 'upstream/y9/sun.h'


def extract(text):
    """Keep the original guard, PS binding, queries and rollback functions verbatim."""
    starts = ('static int sunEnabled(void)', 'static void sunClear(Dev *d)',
              'static int scFix, scOn;', 'static HRESULT sunEnd(Dev *d)')
    if any(text.count(s) != 1 for s in starts):
        raise ValueError('Expected exactly one y9 shadow guard in sun.h')
    a, b, c, d = (text.index(s) for s in starts)
    if not a < b < c < d:
        raise ValueError('Unexpected y9 shadow function order')
    end = text.index('\n}', d) + 2
    return text[a:b] + '\n' + text[c:end] + '\n'


def wrapper_headers(gfx, folder):
    """Additionally test the active draw wrapper when a full layered build is supplied."""
    blades = (gfx / 'blades.c').read_text(encoding='utf-8')
    paving = (gfx / 'paving_d9.h').read_text(encoding='utf-8')
    begin = 'sunBegin(d); if (smRestore) return smRestore;'
    if blades.count(begin) != 1 or '#define IDirect3DDevice9_GetPixelShader(d, p) psGet(d, p)' not in blades:
        raise ValueError('Check the shadow entry path in blades.c')
    for text, signature, name in ((blades, 'static HRESULT WINAPI Draw(Dev *d,', 'draw_impl.h'),
                                  (paving, 'static int rpDraw(Dev *d,', 'paving_impl.h')):
        if text.count(signature) != 1:
            raise ValueError('Missing draw function ' + signature)
        i = text.index(signature)
        (folder / name).write_text(text[i:text.index('\n}', i)+2] + '\n', encoding='utf-8')
    (folder / 'begin_impl.h').write_text(begin + '\n', encoding='utf-8')


def main(source):
    gfx = None
    if source == '-':
        text = sys.stdin.read()
    else:
        path = Path(source)
        gfx = path if path.is_dir() else path.parent
        text = (gfx / 'sun.h' if path.is_dir() else path).read_text(encoding='utf-8')
    with tempfile.TemporaryDirectory(prefix='shadow-guard-') as name:
        folder = Path(name)
        (folder / 'shadow_impl.h').write_text(extract(text), encoding='utf-8')
        flags = []
        if gfx and (gfx / 'paving_d9.h').is_file():
            wrapper_headers(gfx, folder)
            flags.append('-DROME_DRAW')
        env = dict(os.environ, TMPDIR=str(folder))
        subprocess.run(['clang', '-std=c11', '-O1', '-g', '-Wall', '-Wextra', '-Werror',
                        '-fsanitize=address,undefined', '-fno-sanitize-recover=all', '-I.',
                        *flags, str(HERE / 'shadow_guard.c'), '-lm', '-o', 'check'],
                       cwd=folder, env=env, check=True)
        subprocess.run(['./check'], cwd=folder, env=env, check=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', nargs='?', default=str(DEFAULT))
    main(parser.parse_args().source)

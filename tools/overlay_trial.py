#!/usr/bin/env python3
"""Verify or switch a local Rome 01 bundle on Linux. No implicit game path."""
import argparse
import ctypes
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

import catalog
import overlay_proxy
import trial
from trial import MODULE, ROOT, require, sha

PROXY, CFG, MAPS = 'd3d9.dll', 'gfx_auto.txt', 'gfx_r01'
SAVE, STAGE = '.roma01-backup', '.roma01-stage'
METADATA = ('manifest.json', 'candidate.json', 'overlay.json')
DIST = (*METADATA, PROXY, MODULE)
MAX = 32 << 20
HOLDS = 'holds.bin'        # the one file beside the maps, for the holds layer
RESERVED = {n.casefold(): n for n in (CFG, PROXY, MAPS, MODULE, SAVE, STAGE, trial.BACKUP, 'gfx_plug.txt')}


def folder(path):
    require(not path.is_symlink() and path.is_dir(), 'Expected real directory ' + path.name)
    return path


def file(path):
    require(not path.is_symlink() and path.is_file(), 'Expected regular file ' + path.name)
    return path


def exactly(path, names):
    require({p.name for p in folder(path).iterdir()} == set(names), 'Unexpected contents of ' + path.name)


def checked(path, expected):
    require(sha(file(path)) == expected, 'Changed ' + path.name)


def document(path):
    def unique(rows):
        result = dict(rows)
        require(len(result) == len(rows), 'Duplicate JSON key in ' + path.name)
        return result
    obj = json.loads(file(path).read_bytes(), object_pairs_hook=unique)
    require(isinstance(obj, dict), 'Expected JSON object in ' + path.name)
    return obj


def check_build(hashes):
    for name in (MODULE, 'manifest.json', 'candidate.json'):
        checked(ROOT / 'dist' / name, hashes[name])
    with tempfile.TemporaryDirectory(prefix='roma01-build-') as tmp:
        out = Path(tmp) / 'new'
        subprocess.run([sys.executable, '-B', ROOT / 'tools/overlay_proxy.py', '--out', out],
                       check=True, stdout=subprocess.DEVNULL)
        for name in (PROXY, 'overlay.json'):
            checked(out / 'dist' / name, hashes[name])


class Bundle:
    def __init__(self, path, verify):
        self.dist = folder(path / 'dist')
        exactly(self.dist, DIST)
        self.maps = folder(path / MAPS)
        self.inputs = {p: stamp(p) for p in (self.dist, path / 'pack.json', self.maps)}
        self.hashes = {n: sha(file(self.dist / n)) for n in DIST}
        self.hashes['pack.json'] = sha(file(path / 'pack.json'))
        if verify:
            check_build(self.hashes)
        manifest, candidate, proxy = (document(self.dist / n) for n in METADATA)
        pack = document(path / 'pack.json')
        self.base = manifest['base']
        self.old = manifest['base_sha256']
        require(type(pack['schema']) is int and pack['schema'] == 1 and
                self.base in ('gfx_y6.dll', 'gfx_y8.dll', 'gfx_y9.dll') and
                manifest['module'] == candidate['module'] == proxy['module'] == MODULE and
                proxy['folder'] == MAPS and proxy['max_texture_bytes'] == MAX and
                manifest['proxy_sha256'] == proxy['base_proxy_sha256'] == overlay_proxy.BASE and
                pack['proxy_sha256'] == proxy['proxy_sha256'] == self.hashes[PROXY] and
                pack['module_sha256'] == manifest['module_sha256'] == candidate['sha256'] == self.hashes[MODULE],
                'Bundle and release hashes disagree')
        self.aux = dict(manifest.get('additional', {}))
        self.aux['w_0ee03349.tex'] = manifest['height_sha256']
        self.files = pack['files']
        require(isinstance(self.files, dict) and self.files, 'Empty pack')
        for name, row in self.files.items():
            require(re.fullmatch(r'(w_)?[0-9a-f]{8}\.tex', name) and isinstance(row, dict) and
                    type(row['bytes']) is int and 20 < row['bytes'] <= MAX and
                    all(re.fullmatch('[0-9a-f]{64}', row[k]) for k in ('source', 'result')),
                    'Invalid texture entry')
        self.extra = pack.get('extra', {})
        require(isinstance(self.extra, dict) and set(self.extra) <= {HOLDS}, 'Unknown extra file')
        for row in self.extra.values():
            require(isinstance(row, dict) and type(row['bytes']) is int and 16 < row['bytes'] <= MAX and
                    re.fullmatch('[0-9a-f]{64}', row['result']), 'Invalid extra entry')

    def verify_extra(self, folder):
        for name, row in self.extra.items():
            require(file(folder / name).stat().st_size == row['bytes'], 'Wrong size ' + name)
            checked(folder / name, row['result'])

    def validate_sources(self, game):
        hd = folder(game / 'gfx_hd')
        for name in self.aux:
            require(re.fullmatch(r'[a-z0-9_]+\.tex', name), 'Invalid dependency name')
        for p in (game / self.base, hd / 'index.bin', *(hd / n for n in self.aux.keys() | self.files.keys())):
            self.inputs[p] = stamp(file(p))
        checked(game / self.base, self.old)
        for name, digest in self.aux.items():
            checked(hd / name, digest)
        index = file(hd / 'index.bin')
        require(index.stat().st_size <= 32 << 20, 'Oversized index')
        keys, info = catalog.index_summary(index, set())
        require(keys and not info['trailing_bytes'] and info['strictly_increasing_input_crc'],
                'Invalid texture index')
        exactly(self.maps, {**self.files, **self.extra})
        self.verify_extra(self.maps)
        for name, row in self.files.items():
            require(name.removeprefix('w_')[:8] in keys, 'Unindexed ' + name)
            src, dst = file(hd / name), file(self.maps / name)
            size = row['bytes']
            require(src.stat().st_size == dst.stat().st_size == size, 'Wrong size ' + name)
            w, h, fmt, _, status = layout = catalog.header(src, size)
            require(status == 'ok' and max(w, h) <= 16384 and fmt in (('L8',) if name.startswith('w_') else ('DXT1','DXT3','DXT5','A8R8G8B8'))
                    and catalog.header(dst, size) == layout, 'HD01 layout changed ' + name)
            checked(src, row['source'])
            checked(dst, row['result'])
        self.unchanged(game)

    def unchanged(self, game):
        folder(game / 'gfx_hd')
        for p, original in self.inputs.items():
            require(stamp(p) == original, 'Changed during transaction: ' + p.name)

    def payload(self, root, pair):
        checked(pair / PROXY, self.hashes[PROXY])
        require(file(pair / CFG).read_bytes() == MODULE.encode(), 'Changed overlay selector')
        checked(root / MODULE, self.hashes[MODULE])
        exactly(root / MAPS, {**self.files, **self.extra})
        self.verify_extra(root / MAPS)
        for name, row in self.files.items():
            checked(root / MAPS / name, row['result'])

    def current(self, game, active):
        old = game
        if active:
            old = game / SAVE
            exactly(old, (CFG, PROXY, 'receipt.json'))
            self.payload(game, game)
        else:
            require(not any(os.path.lexists(game / n) for n in (MODULE, MAPS, SAVE)),
                    'Existing overlay or incomplete trial')
        checked(old / PROXY, overlay_proxy.BASE)
        selector = file(old / CFG).read_bytes()
        require(selector in [self.base.encode() + suffix for suffix in (b'', b'\n', b'\r\n')],
                'Unexpected original selector')
        receipt = {'schema': 1, 'previous': selector.hex(), 'hashes': self.hashes}
        if active:
            require(receipt == document(old / 'receipt.json'), 'Wrong bundle or changed backup')
        return receipt


def guard(game, writing):
    file(game / 'ACBSP.exe')
    for p in game.iterdir():
        require(RESERVED.get(p.name.casefold(), p.name) == p.name, 'Ambiguous name ' + p.name)
    require(not any(os.path.lexists(game / n) for n in ('gfx_plug.txt', trial.BACKUP)),
            'Pending hot swap or another trial')
    if writing:
        require(trial.idle(), 'Close the game first')


def stage_files(game, stage, bundle, receipt):
    save = stage / SAVE
    save.mkdir()
    trial.separate(save / 'receipt.json', json.dumps(receipt, sort_keys=True).encode())
    trial.separate(save / CFG, MODULE.encode())
    trial.separate(save / PROXY, file(bundle.dist / PROXY).read_bytes())
    for name in (CFG, PROXY):
        (save / name).chmod(file(game / name).stat().st_mode & 0o777)
    trial.separate(stage / MODULE, file(bundle.dist / MODULE).read_bytes())
    (stage / MAPS).mkdir()
    for name in (*bundle.files, *bundle.extra):
        trial.separate(stage / MAPS / name, file(bundle.maps / name).read_bytes())
    bundle.payload(stage, save)


def stamp(path):
    if not os.path.lexists(path):
        return None
    require(not path.is_symlink(), 'Unexpected link ' + path.name)
    st = path.stat()
    if path.is_dir():
        return st.st_dev, st.st_ino, {f.name: stamp(f) for f in path.iterdir()}
    return st.st_dev, st.st_ino, st.st_size, st.st_mtime_ns


def rename(a, b, exchange):
    # Linux RENAME_EXCHANGE or RENAME_NOREPLACE. Both endpoints stay on one filesystem.
    fn = getattr(ctypes.CDLL(None, use_errno=True), 'renameat2', None)
    require(fn is not None, 'Requires Linux renameat2')
    if fn(-100, os.fsencode(a), -100, os.fsencode(b), 2 if exchange else 1):
        err = ctypes.get_errno()
        raise OSError(err, os.strerror(err), a.name)


def switch(game, bundle, receipt, enable):
    stage = game / STAGE
    save = stage / SAVE
    moves = [(stage / MAPS, game / MAPS, False), (stage / MODULE, game / MODULE, False),
             (save / PROXY, game / PROXY, True), (save / CFG, game / CFG, True),
             (save, game / SAVE, False)]
    if not enable:
        moves = [(b, a, swap) for a, b, swap in reversed(moves)]
    done = []
    moving = None
    safe = True
    stage.mkdir(mode=0o700)
    try:
        if enable:
            stage_files(game, stage, bundle, receipt)
        require(bundle.current(game, not enable) == receipt, 'Changed during staging')
        bundle.unchanged(game)
        for a, b, swap in moves:
            guard(game, True)
            left, right = stamp(a), stamp(b)
            require(left is not None and (right is not None) == swap, 'Unexpected transaction state')
            moving = (b, a, swap, left, right)
            rename(a, b, swap)
            done.append(moving)
            moving = None
        require(bundle.current(game, enable) == receipt, 'Changed during switch')
        if not enable:
            bundle.payload(stage, save)
            require(document(save / 'receipt.json') == receipt, 'Changed receipt')
        bundle.unchanged(game)
        guard(game, True)
    except BaseException:
        # Keep every displaced file if an outside writer prevents safe rollback.
        safe = False
        # A signal can arrive between a successful renameat2 and done.append.
        if moving is not None and (not done or done[-1] is not moving):
            dst, src, _, left, right = moving
            if stamp(src) != left:
                require(stamp(src) == right and stamp(dst) == left, 'Interrupted move. Preserve ' + STAGE)
                done.append(moving)
        for a, b, swap, left, right in reversed(done):
            require(stamp(a) == left and stamp(b) == right,
                    'Concurrent change during rollback. Preserve ' + STAGE)
            rename(a, b, swap)
        safe = True
        raise
    finally:
        if safe:
            shutil.rmtree(stage)


def action(game, bundle, command):
    require(command in ('status', 'enable', 'undo'), 'Unknown command')
    for path in (game, bundle):
        folder(path)
        require(Path(os.path.abspath(path)) == path.resolve() and not path.resolve().is_relative_to(ROOT),
                'Use real paths outside the source tree')
    game, bundle = game.resolve(), bundle.resolve()
    require(not game.is_relative_to(bundle) and not bundle.is_relative_to(game), 'Overlapping directories')
    with trial.lock(game):
        guard(game, command != 'status')
        require(not os.path.lexists(game / STAGE), 'Unfinished transaction. Preserve ' + STAGE)
        active = os.path.lexists(game / SAVE)
        if command != 'status':
            require(active == (command == 'undo'), 'Trial state does not match command')
        pack = Bundle(bundle, verify=command != 'undo')
        receipt = pack.current(game, active)
        pack.validate_sources(game)
        guard(game, command != 'status')
        if command == 'status':
            return ('Active' if active else 'Inactive') + f'. Verified {len(pack.files)} maps' + (' and ' + HOLDS if pack.extra else '') + '.'
        switch(game, pack, receipt, command == 'enable')
        return 'Selected for next launch.' if command == 'enable' else 'Restored ' + pack.base


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('command', choices=['status', 'enable', 'undo'])
    parser.add_argument('--game', type=Path, required=True)
    parser.add_argument('--bundle', type=Path, required=True)
    args = parser.parse_args()
    try:
        print(action(args.game, args.bundle, args.command))
    except (OSError, ValueError, KeyError, TypeError, subprocess.CalledProcessError) as error:
        parser.exit(2, 'Stopped. ' + str(error) + '\n')

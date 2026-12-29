"""Filesystem transactions use disposable synthetic files. Never consult a game path."""
import hashlib
import importlib.util
import json
from pathlib import Path
import stat
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import overlay_trial as app
sys.path.insert(0, str(Path(__file__).resolve().parent))
import pack_roundtrip


class BuildIdentity(unittest.TestCase):
    def test_roundtrip_rejects_an_older_candidate_on_the_same_base(self):
        with tempfile.TemporaryDirectory() as root:
            build, bundle = Path(root)/'build', Path(root)/'package'
            names = (app.MODULE, 'candidate.json', 'manifest.json')
            for path in (build, bundle):
                (path/'dist').mkdir(parents=True)
                for name in names:
                    (path/'dist'/name).write_text(name)
            pack_roundtrip.check_candidate(build,bundle)
            for name in names:
                target = bundle/'dist'/name
                target.write_text('old')
                with self.assertRaisesRegex(ValueError, 'does not match the requested build'):
                    pack_roundtrip.roundtrip(build, Path(root)/'absent', bundle)
                target.write_text(name)


def digest(b):
    return hashlib.sha256(b).hexdigest()


def write(path, obj):
    path.write_text(json.dumps(obj))


def hd(body, w=8, h=4):
    return struct.pack('<4sII4sI', b'HD01', w, h, b'DXT1', 1) + body * 16


def snapshot(folder):
    def item(p):
        if p.is_symlink():
            return p.readlink()
        return stat.S_IMODE(p.stat().st_mode), p.read_bytes() if p.is_file() else None
    return {f.relative_to(folder): item(f) for f in folder.rglob('*')}


class Trial(unittest.TestCase):
    def mock(self, owner, name, **options):
        fake = patch.object(owner, name, **options)
        self.addCleanup(fake.stop)
        return fake.start()

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        game, bundle = Path(tmp.name) / 'game', Path(tmp.name) / 'bundle'
        self.game, self.bundle = game, bundle
        self.key = '0123abcd.tex'
        for p in (game / 'gfx_hd', bundle / app.MAPS, bundle / 'dist'):
            p.mkdir(parents=True)
        self.source = game / 'gfx_hd' / self.key
        self.target = bundle / app.MAPS / self.key
        self.source.write_bytes(hd(b'A'))
        self.target.write_bytes(hd(b'B'))
        (game / 'gfx_hd/index.bin').write_bytes(struct.pack('<II', 4, 0x0123abcd))
        (game / 'gfx_hd/w_0ee03349.tex').write_bytes(b'height')
        (game / 'gfx_hd/w_5df42f6c.tex').write_bytes(b'fronton')
        (game / 'ACBSP.exe').write_bytes(b'synthetic')
        (game / 'gfx_y8.dll').write_bytes(b'baseline')
        (game / app.CFG).write_bytes(b'gfx_y8.dll\r\n')
        (game / app.CFG).chmod(0o640)
        (game / app.PROXY).write_bytes(b'old')
        old = digest(b'old')
        self.mock(app.overlay_proxy, 'BASE', new=old)
        self.idle = self.mock(app.trial, 'idle', return_value=True)
        dist = bundle / 'dist'
        (dist / app.PROXY).write_bytes(b'new')
        (dist / app.MODULE).write_bytes(b'module')
        write(dist / 'manifest.json',
              dict(module=app.MODULE, base='gfx_y8.dll', base_sha256=digest(b'baseline'),
                   proxy_sha256=old, module_sha256=digest(b'module'), height_sha256=digest(b'height'),
                   additional={self.key: app.sha(self.source), 'w_5df42f6c.tex': digest(b'fronton')}))
        write(dist / 'candidate.json', dict(module=app.MODULE, sha256=digest(b'module')))
        write(dist / 'overlay.json',
              dict(module=app.MODULE, base_proxy_sha256=old, proxy_sha256=digest(b'new'),
                   folder=app.MAPS, max_texture_bytes=app.MAX))
        self.pack = dict(schema=1, files={self.key: dict(source=app.sha(self.source),
                         result=app.sha(self.target), bytes=self.target.stat().st_size)},
                         proxy_sha256=digest(b'new'), module_sha256=digest(b'module'))
        write(bundle / 'pack.json', self.pack)
        expected = {name: app.sha(dist / name) for name in app.DIST}
        def trusted(hashes):
            for name, value in expected.items():
                app.require(hashes[name] == value, 'Binary drift')
        self.trust = self.mock(app, 'check_build', side_effect=trusted)
        self.before = snapshot(game)

    def act(self, command):
        return app.action(self.game, self.bundle, command)

    def refused(self, command):
        before = snapshot(self.game)
        with self.assertRaises((ValueError, KeyError, TypeError, OSError)):
            self.act(command)
        self.assertEqual(before, snapshot(self.game))

    def test_missing_or_changed_fronton_rejected_before_enable(self):
        height = self.game / 'gfx_hd/w_5df42f6c.tex'
        height.write_bytes(b'fr0nton')
        self.refused('enable')
        height.unlink()
        self.refused('enable')
        height.write_bytes(b'fronton')
        self.assertIn('Inactive', self.act('status'))

    def test_roundtrip(self):
        package = snapshot(self.bundle)
        self.assertIn('Inactive', self.act('status'))
        self.assertEqual(snapshot(self.game), self.before)
        self.act('enable')
        self.assertIn('Active', self.act('status'))
        self.assertEqual((self.game / app.PROXY).read_bytes(), b'new')
        self.assertEqual((self.game / app.CFG).read_bytes(), app.MODULE.encode())
        self.assertEqual((self.game / app.SAVE / app.CFG).read_bytes(), b'gfx_y8.dll\r\n')
        self.assertEqual((self.game / app.MAPS / self.key).read_bytes(), hd(b'B'))
        self.assertEqual(self.source.read_bytes(), hd(b'A'))
        self.refused('enable')
        self.trust.side_effect = AssertionError('Undo must use the recorded bundle')
        self.act('undo')
        self.assertEqual(snapshot(self.game), self.before)
        self.assertEqual(snapshot(self.bundle), package)
        self.refused('undo')

    def test_holds_list_is_carried_verified_and_removed(self):
        body = b'ACBH' + b'x' * 40
        inside = self.bundle / app.MAPS / 'holds.bin'
        inside.write_bytes(body)
        self.refused('enable')                              # present but not listed
        row = {'bytes': len(body), 'result': digest(body)}
        def listed(extra):
            write(self.bundle / 'pack.json', {**self.pack, 'extra': extra})
        for bad in ({'other.bin': row}, {'../holds.bin': row}, {'holds.bin': {**row, 'bytes': 9}}, {'holds.bin': {**row, 'bytes': 45}},
                    {'holds.bin': {**row, 'result': '0' * 64}}, {'holds.bin': {'bytes': 44}}, ['holds.bin']):
            listed(bad)
            self.refused('enable')
        listed({'holds.bin': row})
        inside.unlink()
        self.refused('enable')                              # listed but absent
        inside.write_bytes(body)
        self.act('enable')
        self.assertIn('holds.bin', self.act('status'))
        placed = self.game / app.MAPS / 'holds.bin'
        self.assertEqual(placed.read_bytes(), body)
        placed.write_bytes(body[:-1] + b'y')
        for cmd in ('status', 'undo'):
            self.refused(cmd)
        placed.write_bytes(body)
        self.act('undo')
        self.assertEqual(snapshot(self.game), self.before)

    def test_bundle_tool_adds_replaces_and_drops_the_holds_list(self):
        root = self.bundle.parent
        (root / 'maps').mkdir()
        # The real writer, so that make.py, bundle.py and the module cannot disagree about the version.
        spec = importlib.util.spec_from_file_location('holds_make', app.ROOT / 'next/holds/make.py')
        writer = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(writer)
        lists = [root / 'a.bin', root / 'b.bin']
        for n, f in enumerate(lists):
            writer.write(f, {(n, 2): (4, 0, 1, 1, (0, 0, 0), (1, 1, 1))}, [bytes(48)])
            self.assertEqual(f.stat().st_size, 16 + 48 + 48)
        self.assertIn(f'h[1]!={writer.VERSION} ', (app.ROOT / 'next/holds/holds_d9.h').read_text())
        old = root / 'old.bin'
        old.write_bytes(b'ACBH' + struct.pack('<I', writer.VERSION - 1) + bytes(40))
        def make(base, out, *more):
            return subprocess.run([sys.executable, '-B', app.ROOT / 'tools/redraw/bundle.py', '--base', base, '--maps', root / 'maps', '--game', self.game,
                '--build', self.bundle / 'dist', '--proxy', self.bundle / 'dist', '--out', root / out, *more], capture_output=True).returncode
        self.assertEqual(make(self.bundle, 'one', '--holds', lists[0]), 0)
        self.assertEqual(make(root / 'one', 'two', '--holds', lists[1]), 0)
        self.assertEqual(make(root / 'two', 'three'), 0)
        self.assertNotEqual(make(self.bundle, 'four', '--holds', self.source), 0)
        self.assertNotEqual(make(self.bundle, 'five', '--holds', old), 0)
        for name, want in (('one', lists[0]), ('two', lists[1]), ('three', None)):
            self.bundle = root / name
            self.assertEqual((self.bundle / app.MAPS / 'holds.bin').exists(), want is not None)
            self.act('enable')
            self.assertEqual('holds.bin' in self.act('status'), want is not None)
            if want:
                self.assertEqual((self.game / app.MAPS / 'holds.bin').read_bytes(), want.read_bytes())
            self.act('undo')
            self.assertEqual(snapshot(self.game), self.before)

    def test_stale_pending_running_and_links(self):
        for name in (app.SAVE, app.STAGE, app.MAPS):
            f = self.game / name
            f.mkdir()
            self.refused('enable')
            f.rmdir()
        for name in (app.MODULE, app.trial.BACKUP, 'gfx_plug.txt', 'GFX_R01', 'D3D9.DLL'):
            f = self.game / name
            f.touch()
            self.refused('enable')
            f.unlink()
        (self.game / app.MAPS).symlink_to(self.game / 'gfx_hd')
        self.refused('enable')
        (self.game / app.MAPS).unlink()
        self.idle.return_value = False
        self.refused('enable')
        self.idle.return_value = True
        self.target.unlink()
        self.target.symlink_to(self.source)
        self.refused('enable')

    def test_bad_release_or_input(self):
        for p in (self.game / app.PROXY, self.game / app.CFG, self.game / 'gfx_y8.dll',
                  self.game / 'gfx_hd/w_0ee03349.tex', self.game / 'gfx_hd/index.bin',
                  self.source, self.target, *(self.bundle / 'dist' / n for n in app.DIST)):
            old = p.read_bytes()
            p.write_bytes(b'changed')
            self.refused('enable')
            p.write_bytes(old)
        self.target.write_bytes(hd(b'B', 4, 8))
        self.pack['files'][self.key]['result'] = app.sha(self.target)
        write(self.bundle / 'pack.json', self.pack)
        self.refused('enable')
        self.pack['files']['../x.tex'] = self.pack['files'].pop(self.key)
        write(self.bundle / 'pack.json', self.pack)
        self.refused('enable')

    def test_changed_installation_refuses_undo(self):
        self.act('enable')
        for p in (self.game / app.PROXY, self.game / app.CFG, self.game / app.MODULE,
                  self.game / app.MAPS / self.key, self.game / app.SAVE / app.PROXY,
                  self.game / app.SAVE / app.CFG, self.game / app.SAVE / 'receipt.json',
                  self.bundle / 'pack.json', self.bundle / 'dist' / 'candidate.json'):
            old = p.read_bytes()
            p.write_bytes(b'{}')
            self.refused('undo')
            p.write_bytes(old)
        (self.game / app.MAPS / 'unrelated.tex').touch()
        self.refused('undo')

    def test_all_rename_failures_reverse_cleanly(self):
        real = app.rename
        for cmd in ('enable', 'undo'):
            for failure in range(1, 6):
                calls = 0
                def flaky(*args):
                    nonlocal calls
                    calls += 1
                    if calls == failure:
                        raise OSError('synthetic I/O failure')
                    real(*args)
                with self.subTest(cmd=cmd, step=failure), patch.object(app, 'rename', side_effect=flaky):
                    self.refused(cmd)
                    self.assertEqual(calls, failure * 2 - 1)
            self.act(cmd)
        self.assertEqual(snapshot(self.game), self.before)

    def test_staging_disk_full_and_start_after_swap(self):
        with patch.object(app.trial, 'separate', side_effect=OSError('full')):
            self.refused('enable')
        for cmd in ('enable', 'undo'):
            self.idle.side_effect = [True] * 7 + [False]
            self.refused(cmd)
            self.idle.side_effect = None
            self.act(cmd)

    def test_source_change_after_staging_preserved(self):
        stage = app.stage_files
        def mutate(*args):
            stage(*args)
            self.source.write_bytes(hd(b'C'))
        with patch.object(app, 'stage_files', side_effect=mutate), self.assertRaisesRegex(ValueError, 'Changed'):
            self.act('enable')
        self.assertEqual(self.source.read_bytes(), hd(b'C'))
        self.source.write_bytes(hd(b'A'))
        self.assertEqual(snapshot(self.game), self.before)

    def test_new_owner_cannot_be_replaced(self):
        real = app.rename
        def conflict(a, b, swap):
            if b.name == app.MODULE:
                b.write_bytes(b'other writer')
            real(a, b, swap)
        with patch.object(app, 'rename', side_effect=conflict), self.assertRaises(FileExistsError):
            self.act('enable')
        self.assertEqual((self.game / app.MODULE).read_bytes(), b'other writer')
        (self.game / app.MODULE).unlink()
        self.assertEqual(snapshot(self.game), self.before)

    def test_interrupt_immediately_after_proxy_exchange(self):
        real = app.rename
        for cmd in ('enable', 'undo'):
            interrupted = False
            def signal(a, b, swap):
                nonlocal interrupted
                real(a, b, swap)
                if swap and a.name == app.PROXY and not interrupted:
                    interrupted = True
                    raise KeyboardInterrupt
            before = snapshot(self.game)
            with patch.object(app, 'rename', side_effect=signal), self.assertRaises(KeyboardInterrupt):
                self.act(cmd)
            self.assertEqual(snapshot(self.game), before)
            self.act(cmd)

    def test_failed_rollback_retains_original_files(self):
        real = app.rename
        calls = 0
        def fail(*args):
            nonlocal calls
            calls += 1
            if calls >= 5:
                raise OSError('device stopped')
            real(*args)
        with patch.object(app, 'rename', side_effect=fail), self.assertRaises(OSError):
            self.act('enable')
        saved = self.game / app.STAGE / app.SAVE
        self.assertEqual((saved / app.PROXY).read_bytes(), b'old')
        self.assertEqual((saved / app.CFG).read_bytes(), b'gfx_y8.dll\r\n')
        self.refused('status')
        self.refused('undo')


class Build(unittest.TestCase):
    def test_real_reference(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / 'build'
            subprocess.run([sys.executable, '-B', app.ROOT / 'tools/overlay_proxy.py', '--out', out],
                           check=True, stdout=subprocess.DEVNULL)
            hashes = {n: app.sha((out if n in (app.PROXY, 'overlay.json') else app.ROOT) / 'dist' / n)
                      for n in app.DIST}
            app.check_build(hashes)
            for name in (app.MODULE, app.PROXY):
                with self.assertRaises(ValueError):
                    app.check_build({**hashes, name: '0' * 64})


if __name__ == '__main__':
    unittest.main()

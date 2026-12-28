"""CPU tests for the three renderer baselines. All writes stay in temporary trees."""
import hashlib
import json
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import baseline
import next as candidate
import trial

UPDATE = ROOT / 'upstream/y8'
CHANGES = json.loads((UPDATE / 'changes.json').read_text())


def digest(data):
    return hashlib.sha256(data).hexdigest()


class TestBaseline(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.tmp = Path(tmp.name)
        # A missing mock must not start a build or inspect running processes.
        guard = patch('subprocess.run', side_effect=AssertionError('unexpected process'))
        guard.start()
        self.addCleanup(guard.stop)

    def clone(self, dest):
        return shutil.copytree(ROOT / 'upstream/gfx', dest / 'gfx')

    def reject_without_writes(self, gfx, reason):
        with patch.object(shutil, 'copyfile', side_effect=AssertionError('early copy')), \
             patch.object(Path, 'unlink', side_effect=AssertionError('early delete')), \
             self.assertRaisesRegex(ValueError, reason):
            baseline.overlay(gfx, UPDATE)

    def test_real_overlay_and_repeat(self):
        gfx = self.clone(self.tmp)
        self.assertTrue((gfx / 'dof.h').is_file())
        self.assertFalse((gfx / 'tear.h').exists())
        baseline.overlay(gfx, UPDATE)
        for name, pair in CHANGES.items():
            with self.subTest(name=name):
                self.assertEqual(baseline.digest(gfx / name), pair['after'])
        for name in ('dof.h', 'ao/dofc.hlsl', 'ao/dofg.hlsl'):
            self.assertFalse((gfx / name).exists())
        self.assertIn('#include "tear.h"', (gfx / 'blades.c').read_text())
        self.assertNotIn('#include "dof.h"', (gfx / 'blades.c').read_text())
        self.assertTrue((gfx / 'tear.h').is_file())
        self.reject_without_writes(gfx, 'Baseline mismatch')

    def test_last_input_mismatch_precedes_all_writes(self):
        gfx = self.clone(self.tmp)
        last = next(name for name in reversed(CHANGES) if CHANGES[name]['before'])
        (gfx / last).write_bytes(b'local edit')
        self.reject_without_writes(gfx, 'Baseline mismatch for ' + last)
        self.assertEqual((gfx / last).read_bytes(), b'local edit')

    def test_releases_and_unknown_version(self):
        self.assertEqual(baseline.DEFAULT, 'y9')
        for key in ('y6', 'y8', 'y9'):
            info = baseline.release(key)
            self.assertEqual(info['version'], key)
            module = f'gfx_{key}.dll'
            self.assertEqual(info['files']['gfx_auto.txt']['sha256'], digest(module.encode()))
            self.assertIn(module, info['files'])
        with patch.object(baseline, 'reproduce') as reproduce:
            for version in ('y7', '../y8', '', None):
                with self.subTest(version=version), self.assertRaisesRegex(ValueError, 'Unsupported'):
                    candidate.build(self.tmp / 'unexpected', [], version)
            reproduce.assert_not_called()
        self.assertFalse((self.tmp / 'unexpected').exists())

    def test_inconsistent_release_manifest(self):
        path = self.tmp / 'upstream/y8/release.json'
        path.parent.mkdir(parents=True)
        for version, module in [('y6', 'gfx_y8.dll'), ('y8', 'gfx_y6.dll')]:
            path.write_text(json.dumps({'version': version, 'files': {module: {}}}))
            with patch.object(baseline, 'ROOT', self.tmp), self.assertRaisesRegex(
                    ValueError, 'Wrong baseline manifest'):
                baseline.release('y8')

    def test_prepare_checks_y8_output_before_packaging(self):
        # A stub module must not satisfy the real renderer hash.
        module = self.tmp / 'gfx_y8.dll'
        module.write_bytes(b'wrong DLL')
        with patch.object(baseline, 'reproduce', side_effect=self.clone), \
             patch.object(baseline, 'plugin', return_value=module) as compile_base, \
             self.assertRaisesRegex(ValueError, 'Cannot reproduce gfx_y8'):
            candidate.build(self.tmp, [], 'y8')
        spec = baseline.release('y8')['files']['gfx_y8.dll']
        compile_base.assert_called_once_with(self.tmp / 'gfx', 'gfx_y8', spec['timestamp'])
        self.assertFalse((self.tmp / 'dist').exists())

    def test_surface_inventory(self):
        table = (ROOT / 'next/surfaces/stone_budget.h').read_text()
        files = candidate.surface_files(table)
        self.assertEqual(len(files), 51)
        self.assertNotIn('w_0ee03349.tex', files)
        self.assertTrue({'grit.tex', '0c66edee.tex', 'w_0c66edee.tex',
                         'd584afbc.tex', 'w_99ec77c0.tex', 'a6ad4fdb.tex',
                         '5df42f6c.tex', 'w_5df42f6c.tex', 'a1afe833.tex',
                         'c28cbda0.tex', 'w_c28cbda0.tex'} <= files)
        for changed in (table + table, table.replace('5df42f6c', '0c66edee'),
                        table.replace('a6ad4fdbu', 'a6ad4fdXX')):
            with self.assertRaises(ValueError):
                candidate.surface_files(changed)

    def test_candidate_manifests(self):
        for version in ('y6', 'y8', 'y9'):
            dest = self.tmp / version
            expected = baseline.release(version)
            base = f'gfx_{version}.dll'
            # Use a synthetic module for the compiler response only. Exercise
            # the real prepare(), overlay(), hash checks and packaging logic.
            info = baseline.release(version)
            stub = b'stub renderer'
            if version != 'y6':
                info['files'][base].update(bytes=len(stub), sha256=digest(stub))

            def compile_module(gfx, name, stamp=0):
                path = gfx / (name + '.dll')
                path.write_bytes(stub if name in ('gfx_y8','gfx_y9') else b'candidate')
                return path

            with self.subTest(version=version), \
                 patch.object(baseline, 'release', return_value=info), \
                 patch.object(baseline, 'reproduce', side_effect=self.clone), \
                 patch.object(baseline, 'plugin', side_effect=compile_module) as renderer, \
                 patch.object(candidate, 'plugin', side_effect=compile_module), \
                 patch('builtins.print'):
                gfx = candidate.build(dest, [], version)
                self.assertEqual(renderer.call_count, int(version != 'y6'))
                self.assertEqual((gfx / 'dof.h').exists(), version == 'y6')
                self.assertEqual((gfx / 'tear.h').exists(), version != 'y6')
                package = dest / 'dist'
                manifest = json.loads((package / 'manifest.json').read_text())
                meta = json.loads((package / 'candidate.json').read_text())
                self.assertEqual(meta['version'], version)
                self.assertEqual(meta['source'], expected['source'])
                self.assertEqual(manifest['base'], base)
                self.assertEqual(manifest['base_sha256'], info['files'][base]['sha256'])
                self.assertEqual(manifest['proxy_sha256'], expected['files']['d3d9.dll']['sha256'])
                self.assertEqual(manifest['module_sha256'], digest(b'candidate'))
                self.assertEqual(manifest['module'], trial.MODULE)
                self.assertEqual(set(manifest['additional']), candidate.surface_files(
                    (ROOT / 'next/surfaces/stone_budget.h').read_text()))
                self.assertEqual((package / trial.MODULE).read_bytes(), b'candidate')

    @patch.object(trial, 'idle', return_value=True)
    def test_y6_package_cannot_override_new_selector(self, _idle):
        game, package = self.tmp / 'game', self.tmp / 'package'
        (game / 'gfx_hd').mkdir(parents=True)
        package.mkdir()
        (game / 'ACBSP.exe').touch()
        manifest = {'base': 'gfx_y6.dll', 'module': trial.MODULE}
        for role, path in [('base', game / 'gfx_y6.dll'), ('proxy', game / 'd3d9.dll'),
                           ('module', package / trial.MODULE), ('height', game / 'gfx_hd/w_0ee03349.tex')]:
            path.write_bytes(role.encode())
            manifest[role + '_sha256'] = digest(role.encode())
        (package / 'manifest.json').write_text(json.dumps(manifest))
        cfg = game / 'gfx_auto.txt'
        current = b'gfx_y8.dll\r\n'
        cfg.write_bytes(current)
        with self.assertRaisesRegex(ValueError, 'Another release selected'):
            trial.action(game, package, 'enable')
        self.assertEqual(cfg.read_bytes(), current)
        self.assertFalse((game / trial.MODULE).exists())
        self.assertFalse((game / trial.BACKUP).exists())
        cfg.write_bytes(b'gfx_y6.dll')
        trial.action(game, package, 'enable')
        cfg.write_bytes(current)
        with self.assertRaisesRegex(ValueError, 'newer release'):
            trial.action(game, package, 'undo')
        self.assertEqual(cfg.read_bytes(), current)
        self.assertTrue((game / trial.BACKUP).is_file())


if __name__ == '__main__':
    unittest.main()

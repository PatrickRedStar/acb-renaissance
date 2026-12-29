"""Metadata-only tests. No executable, image, texture or device is required."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import motion_summary as motion


class MotionSummary(unittest.TestCase):
    def setUp(self):
        private = tempfile.TemporaryDirectory()
        self.addCleanup(private.cleanup)
        root = Path(private.name)
        self.bundle, self.matrix = root/'bundle', root/'matrix'
        self.bundle.mkdir()
        self.matrix.mkdir()
        # Deliberately put the unseen pair first in the bundle. The matrix
        # partitions observed pairs into their own batches.
        pairs = [dict(diffuse=f'{i*2:08x}', normal=f'{i*2+1:08x}', kind='stone',
                      frames=i, stem='PRIVATE_NAME') for i in range(13)]
        files = {r[k]+'.tex': dict(source='0'*64, result='a'*64)
                 for r in pairs for k in ('diffuse', 'normal')}
        self.write(self.bundle/'materials.json',
                   dict(summary=dict(pairs=13, files=26, observed=12), pairs=pairs))
        self.write(self.bundle/'pack.json', dict(files=files))
        self.first = self.matrix/'batch-01'
        for index, group in enumerate([pairs[1:], pairs[:1]], 1):
            folder = self.matrix/f'batch-{index:02d}'
            folder.mkdir()
            cases, verified, lines = [], [], []
            for r in group:
                i = r['frames']
                keys = {k: r[k] for k in ('diffuse', 'normal')}
                case = {k: dict(key=value, original_sha256='0'*64, overlay_sha256='a'*64)
                        for k, value in keys.items()}
                cases.append(dict(case, tail=3))
                verified.append(dict(keys, kind='stone', observed=bool(i), tail_mip=3,
                    pixels=512**2, color_changed=12, xy_changed=15, lit_changed=22,
                    peak=8, lit_rgb_mae=0.1, alpha_changed=0, far_changed=0, repeat_changed=0))
                common = dict(keys, samples=196608, repeat_changed=0)
                lines.extend([
                    dict(common, path='near', base=[2, 20, 10], trial=[2+i, 21+8*i, 11],
                         added=i+1, removed=1),
                    dict(common, path='mid', base=[0, 7, 7], trial=[0, 0, 0], added=0, removed=0),
                    dict(common, path='mip', base=[1, 255, 255], trial=[0, 7, 7], added=0, removed=1),
                ])
            self.write(folder/'inputs.json', dict(private=True, side=512, cases=cases))
            self.write(folder/'verified.json', dict(probes=3072*len(group), fixed_BGRA=[0]*4, rows=verified))
            (folder/'motion.jsonl').write_text(''.join(json.dumps(r)+'\n' for r in lines))
        self.motion = self.first/'motion.jsonl'

    @staticmethod
    def write(path, obj):
        path.write_text(json.dumps(obj))

    def summary(self):
        return motion.summary(self.bundle, self.matrix)

    def test_offset_crop_needs_its_own_samples(self):
        with self.assertRaises((ValueError,OSError)):
            motion.summary(self.bundle,self.matrix,True)
        for folder in self.matrix.glob('batch-*'):
            (folder/'cross.jsonl').write_bytes((folder/'motion.jsonl').read_bytes())
        extra=motion.summary(self.bundle,self.matrix,True)
        ref=motion.summary(self.bundle,self.matrix)
        self.assertNotEqual(extra['scene'],ref['scene'])
        self.assertEqual(extra['paths'],ref['paths'])

    def test_isolated_cli_and_metrics(self):
        result = subprocess.run([sys.executable, '-I', '-B', HERE/'motion_summary.py',
                                 self.bundle, self.matrix], capture_output=True, text=True, check=True)
        self.assertNotIn(str(self.bundle), result.stdout)
        self.assertNotIn('PRIVATE_NAME', result.stdout)
        self.assertFalse(result.stderr)
        report = json.loads(result.stdout)
        self.assertEqual((report['batches'], report['pairs'], report['seen']), (2, 13, 12))
        near, mid, mip = (report['paths'][p] for p in motion.PATHS)
        samples = 13*196608
        self.assertEqual(near['samples'], samples)
        self.assertEqual(near['base']['count'], 26)
        self.assertEqual(near['trial']['count'], 104)
        self.assertEqual(near['base']['sum'], 260)
        self.assertEqual(near['trial']['sum'], 13*21+78*8)
        self.assertEqual((near['added'], near['removed'], near['delta_count']), (91, 13, 78))
        self.assertAlmostEqual(near['added_per_million'], 91*1e6/samples)
        self.assertEqual([r['delta_count'] for r in near['top_growth']], list(range(12, 2, -1)))
        self.assertTrue(all(r['seen'] for r in near['top_growth']))
        self.assertEqual(near['top_growth'][0]['diffuse'], '00000018')
        self.assertEqual(mid['base']['count'], 0)
        self.assertAlmostEqual(mid['base']['mean'], 7/196608)
        self.assertEqual(mip['base']['peak'], 255)
        self.assertEqual(mip['delta_count'], -13)
        self.assertEqual(mip['top_growth'], [])

    def test_reject_incomplete_duplicate_or_reordered_series(self):
        rows = self.motion.read_text().splitlines()
        duplicate_field = rows[0].replace('{', '{"added": 2, ', 1)
        for bad in (rows[:-1], rows+[rows[-1]], [rows[1], rows[0], *rows[2:]],
                    [rows[3], *rows[1:]], [rows[0], *rows[:1], *rows[2:]],
                    [duplicate_field, *rows[1:]], [*rows[:-1], ''], [*rows[:-1], 'bad']):
            self.motion.write_text('\n'.join(bad)+'\n')
            with self.assertRaises(ValueError):
                self.summary()

    def test_reject_invalid_numbers(self):
        rows = self.motion.read_text().splitlines()
        first = json.loads(rows[0])
        for change in (dict(added=1), dict(removed=-1), dict(repeat_changed=1),
                       dict(samples=196609), dict(samples=196608.0), dict(removed=True),
                       dict(added=4, removed=3), dict(base=[2, 15, 8]), dict(base=[2, 16, 10]),
                       dict(base=[2, 21, 7]), dict(trial=[3, 300, 256]), dict(base=[0, 0, 1]),
                       dict(base=[2, 2_000_000, 10]), dict(trial=[3, float('nan'), 11]),
                       dict(trial=[3, 24]), dict(extra=0),
                       dict(base=[196608, 8*196608, 8], trial=[196608, 8*196608, 8],
                            removed=1, added=1)):
            self.motion.write_text('\n'.join([json.dumps(dict(first, **change)), *rows[1:]]))
            with self.subTest(change=change), self.assertRaises(ValueError):
                self.summary()

    def test_reject_mismatched_metadata(self):
        for file, field, patch in [('inputs', 'cases', dict(tail=1)),
                                   ('inputs', 'cases', dict(normal=dict(key='bad'))),
                                   ('inputs', 'cases', dict(normal=dict(key='00000003',
                                       original_sha256='b'*64, overlay_sha256='a'*64))),
                                   ('verified', 'rows', dict(alpha_changed=1)),
                                   ('verified', 'rows', dict(observed=False)),
                                   ('verified', 'rows', dict(far_changed=1)),
                                   ('verified', 'rows', dict(normal='00000009'))]:
            path = self.first/(file+'.json')
            text = path.read_text()
            doc = json.loads(text)
            doc[field][0].update(patch)
            self.write(path, doc)
            with self.subTest(patch=patch), self.assertRaises(ValueError):
                self.summary()
            path.write_text(text)

    def test_reject_missing_or_extra_batch_and_links(self):
        folder = self.matrix/'batch-03'
        folder.mkdir()
        with self.assertRaises(ValueError):
            self.summary()
        folder.rmdir()
        self.motion.rename(self.first/'saved')
        with self.assertRaises(ValueError):
            self.summary()
        self.motion.symlink_to(self.first/'saved')
        with self.assertRaises(ValueError):
            self.summary()
        self.first.rename(self.matrix/'absent')
        with self.assertRaises(ValueError):
            self.summary()


if __name__ == '__main__':
    unittest.main()

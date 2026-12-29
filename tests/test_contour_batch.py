"""Synthetic queue and worker tests. No production maps or C++ tooling."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import material_batch as batch


class ContourBatch(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        self.src, self.out = root / 'source', root / 'batch'
        self.src.mkdir()
        (self.out / 'scratch').mkdir(parents=True)
        (self.out / 'gfx_r01').mkdir()
        self.row = dict(kind='contour', diffuse='f1349b86', normal='678e2727', frames=5, calls=7,
                        stem='RMA_M_Door_01A', signal='uncertain', invalid=0.0, preserve_alpha=True)
        self.job, = batch.select({'items': [self.row]})
        self.height = 'w_f1349b86.tex'
        self.names = ['f1349b86.tex', '678e2727.tex']
        self.hashes = {}
        for key in [*self.names, self.height]:
            p = self.src / key
            p.write_bytes(b'0'*20 + key.encode())
            self.hashes[key] = (p.stat().st_size, batch.sha(p))

    def prepare(self):
        return batch.prepare(self.job, self.src, self.hashes, self.out)

    def test_reject_edited_queue(self):
        for fields in [dict(diffuse='deadbeef'), dict(normal='deadbeef'), dict(stem='Door'),
                       dict(signal='aligned_signal'), dict(invalid=.021), dict(invalid=None),
                       dict(invalid=float('nan')), dict(kind='wood')]:
            with self.subTest(fields=fields), self.assertRaises(ValueError):
                batch.select({'items': [dict(self.row, **fields)]})

    def test_height_is_checked_before_worker(self):
        p = self.src / self.height
        with patch.object(batch.subprocess, 'run') as worker:
            meta = self.hashes.pop(self.height)
            with self.assertRaisesRegex(ValueError, self.height):
                self.prepare()
            self.hashes[self.height] = meta
            p.write_bytes(b'x'*meta[0])
            with self.assertRaisesRegex(ValueError, self.height):
                self.prepare()
            p.unlink()
            with self.assertRaisesRegex(ValueError, self.height):
                self.prepare()
            p.symlink_to(self.src / self.names[0])
            with self.assertRaisesRegex(ValueError, self.height):
                self.prepare()
            worker.assert_not_called()

    def test_height_never_published(self):
        def fake_worker(args, **kwargs):
            self.assertEqual(args[3:], ['f1349b86', '678e2727', 'contour'])
            for name in self.hashes:
                data = (self.src / name).read_bytes()
                (Path(args[2]) / name).write_bytes(data[:-1]+b'!')
            return subprocess.CompletedProcess(args, 0, stdout=json.dumps(dict(blocks=17)))

        with patch.object(batch.subprocess, 'run', side_effect=fake_worker):
            result = self.prepare()
        self.assertEqual(result['status'], 'encoded')
        self.assertEqual(sorted(result['files']), sorted(self.names))
        self.assertEqual(sorted(p.name for p in (self.out / 'gfx_r01').iterdir()), sorted(self.names))
        self.assertEqual(batch.sha(self.src / self.height), self.hashes[self.height][1])

    def test_defer_only_expected_contour_signal(self):
        reason = 'No aligned edge support'
        with patch.object(batch.subprocess, 'run') as worker:
            worker.return_value = subprocess.CompletedProcess([], 2, stderr=reason+'\n')
            self.assertEqual(self.prepare(), dict(self.job, status='deferred', reason=reason))
            for code, text in [(1, reason), (2, reason+' extra')]:
                worker.return_value = subprocess.CompletedProcess([], code, stderr=text)
                with self.assertRaises(RuntimeError):
                    self.prepare()
            self.job['kind'] = 'wood'
            (self.src / self.height).unlink()
            worker.return_value = subprocess.CompletedProcess([], 2, stderr=reason)
            with self.assertRaises(RuntimeError):
                self.prepare()
        self.assertEqual(list((self.out / 'gfx_r01').iterdir()), [])


if __name__ == '__main__':
    unittest.main()

from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import point_summary


def fixture(holdout=False, start=None, candidate=False):
    if start is None:
        start = 51500 if holdout else 37000
    lines = [
        'open draws=1 upper=51 lower=49 rgb_delta=500,331,210',
        'blocked-source draws=1 upper=0 lower=0 rgb_delta=0,0,0',
        'foreground draws=1 upper=0 lower=49 rgb_delta=250,145,112',
        'half-source draws=1 upper=44 lower=40 rgb_delta=250,147,100',
        'day draws=0 upper=0 lower=0 rgb_delta=0,0,0',
        'stale draws=0 upper=0 lower=0 rgb_delta=0,0,0',
        'repeat draws=1 upper=51 lower=49 rgb_delta=500,331,210']
    for fire in (0, 1):
        for z in (4, 10):
            for i, dt in enumerate((0, 12750, 25400, 54200, 72000, 93650)):
                angle = ((33.75, 123.75) if holdout else (0, 67.5))[i%2]
                for hz in (30, 60, 144):
                    for j, mode in enumerate(('open', 'fixed', 'moving')):
                        peak = 18+fire+j+2*i+int(candidate)
                        lines.append(f'POINT fire={fire} z={z} hz={hz} start={start+dt} deg={angle:.2f} '
                                     f'mode={mode} frames={hz+1} rgb=1120 lit=142 ge8={12-4*candidate} '
                                     f'ge16=5 peak={peak} aba8=2 aba16={1-int(candidate)}')
    return lines+[f'POINTS holdout={int(holdout)} base={start} rows=216 frames=17064 day=12', 'PASS']


def build(lab, holdout=False, start=None, candidate=False):
    lab.mkdir()
    start = start if start is not None else (51500 if holdout else 37000)
    lines = fixture(holdout, start, candidate)
    (lab/'point-test.txt').write_text('\r\n'.join(lines)+'\r\n')
    files = ('waft.h', 'waft_code.h', 'waft_math.h', 'waft_point.c', 'waft_point.py', 'atmos.c',
             'test.c', 'waft_gpu.py', 'point.exe')
    fake = {k: (k+'-new' if candidate and k in ('point.exe', 'waft_math.h') else k).encode() for k in files}
    (lab/'point.exe').write_bytes(fake['point.exe'])
    manifest = dict(schema=1, holdout=holdout, start_ms=start,
                    sha256={k:sha256(data).hexdigest() for k, data in fake.items()})
    (lab/'point-inputs.json').write_text(json.dumps(manifest))
    return manifest


class Parser(unittest.TestCase):
    def test_schedule(self):
        for holdout in (False, True):
            rows = point_summary.parse(fixture(holdout), holdout)
            self.assertEqual(len(rows), 216)
            with self.assertRaises(ValueError):
                point_summary.parse(fixture(holdout), not holdout)
        self.assertEqual(len(point_summary.parse(fixture(start=0), start_ms=0)), 216)
        with self.assertRaises(ValueError):
            point_summary.parse(fixture(start=0xffffffff), start_ms=0xffffffff)

    def test_completion_and_order(self):
        rows = fixture()
        for bad in (rows[:-1], rows+[''], rows[:10]+rows[11:],
                    rows[:8]+rows[7:8]+rows[9:], rows[:7]+rows[7:9][::-1]+rows[9:]):
            with self.assertRaises(ValueError):
                point_summary.parse(bad)

    def test_corruption(self):
        for i, old, bad in [
                (0,'upper=51','upper=1'), (1,'draws=1','draws=0'), (2,'lower=49','lower=0'),
                (3,'250','99'), (4,'day','repeat'), (6,'331','311'), (7,'fire=0','fire=1'),
                (7,'hz=30','hz=60'), (7,'z=4','z=5'), (7,'37000','51500'), (7,'deg=0.00','deg=0.0'),
                (7,'mode=open','mode=moving'), (7,'frames=31','frames=30'),
                (7,'lit=142','lit=-1'), (7,'lit=142','lit=0'), (7,'rgb=1120','rgb=141'),
                (7,'rgb=1120','rgb=91591'), (7,'peak=18','peak=232'), (7,'peak=18','peak=15'),
                (7,'ge16=5','ge16=13'), (7,'ge16=5','ge16=0'), (7,'ge8=12','ge8=281'),
                (7,'ge8=12','ge8=012'), (7,'aba8=2','aba8=12'), (7,'aba16=1','aba16=3'),
                (7,'aba16=1','aba16=1 ge8=0'), (-2,'base=37000','base=37001'), (-2,'216','215'),
                (-2,'17064','17063'), (-2,'day=12','day=11'), (-1,'PASS','FAIL')]:
            lines = fixture()
            self.assertIn(old, lines[i])
            lines[i] = lines[i].replace(old, bad)
            with self.subTest(field=old, replacement=bad), self.assertRaises(ValueError):
                point_summary.parse(lines)

    def test_zero_and_single_aba(self):
        lines = fixture()
        prefix = lines[7].split('rgb=')[0]
        lines[7] = prefix+'rgb=31 lit=31 ge8=0 ge16=0 peak=0 aba8=0 aba16=0'
        point_summary.parse(lines)
        lines[7] = prefix+'rgb=16 lit=1 ge8=2 ge16=2 peak=16 aba8=1 aba16=1'
        point_summary.parse(lines)
        with self.assertRaises(ValueError):
            lines[7] = lines[7].replace('ge16=2', 'ge16=1')
            point_summary.parse(lines)


class Summary(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.a, self.b = Path(tmp.name)/'base', Path(tmp.name)/'next'

    def test_summary(self):
        a = build(self.a)
        b = build(self.b, candidate=True)
        s = point_summary.summarize(self.a, self.b)
        self.assertEqual(s['base_sha256'], a['sha256']['point.exe'])
        self.assertEqual(s['next_sha256'], b['sha256']['point.exe'])
        self.assertEqual((s['cases'], s['frames']), (216, 17064))
        fixed = s['modes']['fixed']
        self.assertEqual(fixed['ge8'], [864, 576, -288])
        self.assertEqual(fixed['peak'], [30, 31, 1])
        self.assertEqual(fixed['by_z']['10']['aba16'], [36, 0, -36])
        self.assertEqual(fixed['by_source']['lamp']['peak'], [29, 30, 1])
        self.assertEqual(fixed['by_hz']['144']['transitions'], 24*144)
        self.assertEqual(fixed['by_hz']['30']['triples'], 24*29)
        self.assertEqual(len(fixed['groups']), 12)
        self.assertTrue(all(g['cases'] == 6 for g in fixed['groups']))
        self.assertEqual(sum(g['frames'] for g in fixed['groups']), fixed['frames'])

    def test_incompatible_clock(self):
        build(self.a, start=37000)
        build(self.b, start=37100)
        with self.assertRaises(ValueError):
            point_summary.summarize(self.a, self.b)

    def test_bad_manifest(self):
        build(self.a)
        original = build(self.b)
        path = self.b/'point-inputs.json'
        for change in (dict(schema=True), dict(holdout=0), dict(start_ms=38000),
                       dict(sha256={}), dict(sha256=dict(original['sha256'], **{'waft_code.h':'1'*64}))):
            path.write_text(json.dumps({**original, **change}))
            with self.assertRaises(ValueError):
                point_summary.summarize(self.a, self.b)

    def test_cli_and_invalid_binary(self):
        build(self.a, holdout=True)
        build(self.b, holdout=True, candidate=True)
        cmd = [sys.executable, '-I', '-B', str(HERE/'point_summary.py'), str(self.a), str(self.b), '--holdout']
        run = subprocess.run(cmd, check=True, text=True, capture_output=True)
        self.assertNotIn(str(self.a.parent), run.stdout)
        self.assertEqual(json.loads(run.stdout)['start_ms'], 51500)
        (self.b/'point.exe').write_bytes(b'changed')
        fail = subprocess.run(cmd, text=True, capture_output=True)
        self.assertNotEqual(fail.returncode, 0)
        self.assertNotIn(str(self.a.parent), fail.stderr)
        self.assertEqual(fail.stdout, '')


if __name__ == '__main__':
    unittest.main()

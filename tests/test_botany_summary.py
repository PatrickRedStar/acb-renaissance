from ctypes import c_float
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import botany_summary as report
import botany_release as release


INDEPENDENT = ('47315d18 eb7c5117 ace5e505 46a5fd00 d6cb491b a761c917 '
               'e3db3516 6401050d 8c9df910 fae9e105 6a4a010d 9dda651d').split()


def fixture(candidate=False, holdout=False):
    """Three synthetic pixels plus one transient stem pixel."""
    lines = ['root,fork,axis,detail_pct,step,meters,fade,part,visible,gained,lost,top,pulses,exclusive,vital']
    for n, root in enumerate(INDEPENDENT if holdout else report.ROOTS):
        for axis in range(1, 9):
            for detail in (100, 40):
                prev, older = {}, {}
                fork = int(n % 2 == 0)
                for i in range(65):
                    stop = 8. if detail == 100 else c_float(6.6).value
                    t = min(1., c_float((i/16)/(stop-4)).value)
                    fade = c_float(c_float(t*t).value*c_float(3-2*t).value).value
                    if candidate:
                        pulse = axis == 6 and not fork
                    else:
                        pulse = axis == 4
                    stem = (1 | (8 if pulse and i == 2 else 0)) if i < 16 else 0
                    leaf, bloom = (2, 4) if i < 16 else (0, 0)
                    masks = {'all':stem|leaf|bloom}
                    if n == 0 and axis == 4:
                        masks.update(stem=stem, leaf=leaf, bloom=bloom, no_stem=leaf|bloom,
                                     no_leaf=stem|bloom, no_bloom=stem|leaf)
                    aba = {k: (v ^ prev[k]) & (prev[k] ^ older[k]) if i >= 2 else 0
                           for k, v in masks.items()}
                    for k, v in masks.items():
                        earlier = prev.get(k, v)
                        gained, lost = (v & ~earlier).bit_count(), (earlier & ~v).bit_count()
                        exclusive, vital = 0, 0
                        if 'no_'+k in masks:
                            exclusive = (v & ~masks['no_'+k]).bit_count()
                            vital = (aba['all'] & ~aba['no_'+k]).bit_count()
                        lines.append(f'{root},{fork},{axis},{detail},{i},{4+i/16:.4f},{fade:.8f},{k},'
                                     f'{v.bit_count()},{gained},{lost},{500 if v else 640},'
                                     f'{aba[k].bit_count()},{exclusive},{vital}')
                    older, prev = prev, masks
    return lines


def digest(data):
    return sha256(data).hexdigest()


def build(lab, candidate=False, holdout=False):
    lab.mkdir()
    hashes = {}
    for key in ('botany_gpu.c', 'botany_lab.py', 'dressing.h', '6ee815b7.vs', 'botany.exe'):
        data = (key+('-next' if candidate and key in ('dressing.h', 'botany.exe') else '')).encode()
        hashes[key] = digest(data)
        (lab/key).write_bytes(data)
    (lab/'botany-inputs.json').write_text(json.dumps({'schema':1, 'sha256':hashes}))
    status = 'BOTANY holdout=1' if holdout else 'BOTANY'
    (lab/'botany-test.txt').write_text(f'{status} roots=12 axes=8 rows=13260 reads=12870\nPASS\n')
    (lab/'botany.csv').write_text('\r\n'.join(fixture(candidate, holdout))+'\r\n')


class Parsing(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lines = fixture()

    def test_crop_synchronisation(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root/'botany.csv').write_text('\n'.join(self.lines)+'\n')
            full = ['axis,shape,detail_pct,step,meters,fade,visible,gained,lost,top,pulses']
            for row in self.lines[1:]:
                a = row.split(',')
                if a[0]==report.ROOTS[0] and int(a[2])<=4 and a[7]=='all':
                    full.append(','.join([a[2],'flower',*a[3:7],*a[8:13]]))
            log = root/'dressing-distance.csv'
            log.write_text('\n'.join(full)+'\n')
            (root/'dressing-test.txt').write_text(''.join(
                f'{name} near=50 half=20 hidden=0 repeat=50\n'
                for name in ('flower','stone','herb'))+'PASS\n')
            with patch.object(release.suite, 'sha', return_value=report.VS):
                stats = release.crop_check(root, root, report.VS)
                self.assertEqual(stats['flower']['near'], 50)
                full[40],full[41] = full[41],full[40]
                log.write_text('\n'.join(full)+'\n')
                with self.assertRaises(report.Invalid):
                    release.crop_check(root, root, report.VS)

    def test_schedule(self):
        rows = report.parse(self.lines)
        self.assertEqual(len(rows), 192+12)
        stem = rows['096eb110', 4, 100, 'stem']
        self.assertEqual((stem['vital'], stem['exclusive'], stem['pulses']), (1, 17, 1))
        self.assertEqual(stem['peak_area'], 2)
        self.assertEqual(stem['buried_step'], 16)

    def test_independent_roots(self):
        independent = fixture(holdout=True)
        self.assertTrue(set(INDEPENDENT).isdisjoint(report.ROOTS))
        self.assertEqual(len(set(INDEPENDENT)), 12)
        for lines, holdout in ((independent, False), (self.lines, True)):
            with self.assertRaises(report.Invalid):
                report.parse(lines, holdout)
        # Replacing just the last root must fail even with a valid first root.
        changed = [line.replace(INDEPENDENT[-1], report.ROOTS[-1]) for line in independent]
        with self.assertRaises(report.Invalid):
            report.parse(changed, True)

    def test_corrupt_rows(self):
        lines = self.lines
        stem = next(i for i, line in enumerate(lines) if ',stem,' in line)
        for i, col, new in [(1,0,'23183d17'), (1,1,'0'), (1,2,'2'), (1,3,'40'), (1,4,'1'),
                            (1,5,'4.0'), (2,6,'0.00000000'), (1,7,'stem'), (1,8,'-1'),
                            (1,9,'1'), (1,10,'01'), (1,11,'416'), (2,11,'640'), (2,12,'1'),
                            (3,12,'1'), (3,8,'4'), (17,11,'560'), (1,13,'1'), (1,14,'1'),
                            (stem,13,'0'), (stem,11,'490'), (stem+21,14,'0'), (stem+21,14,'2')]:
            values = lines[i].split(',')
            self.assertNotEqual(values[col], new)
            values[col] = new
            bad = lines.copy()
            bad[i] = ','.join(values)
            with self.subTest(line=i, col=col, new=new), self.assertRaises(report.Invalid):
                report.parse(bad)

    def test_missing_and_duplicate(self):
        for bad in (self.lines[:-1], self.lines+[''], self.lines[:2]+self.lines[1:-1]):
            with self.assertRaises(report.Invalid):
                report.parse(bad)

    def test_final_burial_and_lod(self):
        # A self-consistent reappearance on a fully buried step is invalid.
        lines = self.lines.copy()
        lines[65] = ','.join(lines[65].split(',')[:8]+['1','1','0','500','0','0','0'])
        with self.assertRaises(report.Invalid):
            report.parse(lines)
        lines = self.lines.copy()
        lines[66] = lines[66].replace(',500,', ',501,')
        with self.assertRaises(report.Invalid):
            report.parse(lines)

    def test_empty_part_and_overlapping_pulses(self):
        empty = report.Sample(0, 0, 0, 640, 0, 0, 0)
        self.assertTrue(report.verify_step(empty, [], 'bloom', False))
        seq = [report.Sample(1, 0, 0, 500, 0, 0, 0), report.Sample(0, 0, 1, 640, 0, 0, 0)]
        self.assertTrue(report.verify_step(report.Sample(1, 1, 0, 500, 1, 0, 0), seq, 'all', False))
        self.assertFalse(report.verify_step(report.Sample(1, 1, 0, 500, 2, 0, 0), seq, 'all', False))


class Summary(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        cls.a, cls.b = Path(tmp.name)/'base', Path(tmp.name)/'next'
        build(cls.a)
        build(cls.b, True)
        fake = patch.multiple(report, BASE=digest(b'dressing.h'), VS=digest(b'6ee815b7.vs'))
        fake.start()
        cls.addClassCleanup(fake.stop)

    def test_totals_and_strata(self):
        result = report.summarize(self.a, self.b)
        self.assertNotIn(str(self.a.parent), json.dumps(result, allow_nan=False))
        whole = result['whole']
        self.assertEqual(whole['sweeps'], 192)
        self.assertEqual(whole['pulses'], [24,12,-12])
        self.assertEqual(whole['by_view']['rotated']['pulses'], [0,12,12])
        self.assertEqual(whole['by_view']['original']['pulses'], [24,0,-24])
        self.assertEqual(whole['by_shape']['single']['pulses'], [12,12,0])
        self.assertEqual(whole['by_detail']['100']['pulses'], [12,6,-6])
        self.assertEqual(whole['by_axis']['4']['peak_area'], [4,3,-1])
        self.assertEqual(whole['by_root']['096eb110']['pulses'], [2,0,-2])
        self.assertEqual(whole['peak_area_step'], [3,3,0])
        self.assertEqual(whole['final_visible'], [0,0,0])
        self.assertEqual(whole['area'], [9240,9228,-12])
        self.assertEqual(whole['near_pct_of_base'], 100.)
        self.assertEqual((whole['pulses_lower'], whole['pulses_higher']), (24,12))
        self.assertEqual(len(whole['groups']), 8)
        parts = result['components']['masks']
        self.assertEqual(parts['stem']['vital'], [2,0,-2])
        self.assertEqual(parts['stem']['exclusive'], [34,32,-2])
        self.assertEqual(parts['no_stem']['pulses'], [0,0,0])

    def test_holdout_summary_and_log(self):
        a, b = self.a.parent/'hold_a', self.a.parent/'hold_b'
        build(a, holdout=True)
        build(b, candidate=True, holdout=True)
        out = report.summarize(a, b, holdout=True)
        self.assertTrue(out['holdout'])
        self.assertEqual(out['rotation_deg'], 11.25)
        self.assertEqual(out['components']['root'], INDEPENDENT[0])
        self.assertEqual(list(out['whole']['by_root']), INDEPENDENT)
        self.assertEqual(out['whole']['pulses'], [24,12,-12])
        self.assertEqual(out['components']['masks']['stem']['vital'], [2,0,-2])
        for x, y, holdout in ((a, b, False), (self.a, b, True), (a, self.b, True)):
            with self.assertRaisesRegex(report.Invalid, 'sweep mode'):
                report.summarize(x, y, holdout)
        # A holdout log and an ordinary CSV may have matching executable
        # and input hashes. Neither can override the actual sweep identity.
        (b/'botany.csv').write_bytes((self.b/'botany.csv').read_bytes())
        with self.assertRaisesRegex(report.Invalid, 'schedule'):
            report.read_lab(b, False, True)
        (a/'botany-test.txt').write_bytes((self.a/'botany-test.txt').read_bytes())
        with self.assertRaisesRegex(report.Invalid, 'sweep mode'):
            report.read_lab(a, True, True)

    def test_reject_swapped_or_tampered(self):
        with self.assertRaises(report.Invalid):
            report.summarize(self.b, self.a)
        for name in ('botany.exe', 'dressing.h', 'botany_gpu.c', 'botany_lab.py', '6ee815b7.vs',
                     'botany-test.txt', 'botany-inputs.json'):
            f = self.a/name
            original = f.read_bytes()
            try:
                f.write_bytes(b'{}')
                with self.subTest(name=name), self.assertRaises(report.Invalid):
                    report.read_lab(self.a, True)
            finally:
                f.write_bytes(original)

    def test_differing_fixture_with_matching_manifest(self):
        f, inputs = self.b/'botany_gpu.c', self.b/'botany-inputs.json'
        old, before = f.read_bytes(), inputs.read_bytes()
        try:
            meta = json.loads(before)
            f.write_bytes(b'changed source')
            meta['sha256'][f.name] = digest(f.read_bytes())
            inputs.write_text(json.dumps(meta))
            with self.assertRaisesRegex(report.Invalid, 'fixture sources'):
                report.summarize(self.a, self.b)
        finally:
            f.write_bytes(old)
            inputs.write_bytes(before)

    def test_cli_rejects_synthetic_digests_without_leaking_paths(self):
        result = subprocess.run([sys.executable, '-I', '-B', str(HERE/'botany_summary.py'),
                                 str(self.a), str(self.b)], text=True, capture_output=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(result.stdout, '')
        self.assertNotIn(str(self.a.parent), result.stderr)


if __name__ == '__main__':
    unittest.main()

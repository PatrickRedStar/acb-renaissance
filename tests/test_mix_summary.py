from copy import deepcopy
from itertools import product
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mix_summary as mix

A, B, C = ('1234ef00', 'ab123456'), ('99aabbcc', '98ffffff'), ('112200ff', '0011eeff')
N = 196608


def synthetic(pairs):
    out = []
    for (d, n), view, path in product(pairs, ['motion', 'cross', 'test'], ['near', 'mid', 'mip']):
        # Different distributions across paths, views and pairs. Populate
        # every bin, including all retained and newly appearing events.
        f = (1+(d == B[0]) + 2*(view == 'cross') + 4*(view == 'test') +
             8*(path == 'mid') + 16*(path == 'mip'))
        bins = [N-120*f] + [i*f for i in range(1, 16)]
        stats = []
        for i in range(4):
            count = sum(bins[j] for j in range(16) if (j >> i) % 2)
            stats.append([count, 8*count+f+i, 8+f+i])
        out.append(dict(diffuse=d, normal=n, view=view, path=path, samples=N, stats=stats,
                        bins=bins, repeat_changed=0))
    return out


def write(folder, name, rows):
    (folder/(name+'.jsonl')).write_text(''.join(json.dumps(r)+'\r\n' for r in rows))


def original(folder, pairs):
    result = {}
    for view in ('motion', 'cross'):
        rows = []
        for r in synthetic(pairs):
            if r['view'] != view:
                continue
            b = r['bins']
            rows.append(dict(diffuse=r['diffuse'], normal=r['normal'], path=r['path'], samples=N,
                             base=r['stats'][0], trial=r['stats'][3], repeat_changed=0,
                             added=b[8]+b[10]+b[12]+b[14], removed=b[1]+b[3]+b[5]+b[7]))
        result[view] = rows
        write(folder, view, rows)
    return result


class Summary(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.folder = Path(tmp.name)
        self.ref = self.folder/'old'
        self.ref.mkdir()
        self.old = original(self.ref, [A, B, C])
        self.rows = synthetic([B, A])
        write(self.folder, 'mix', self.rows)

    def test_validate_reordered_subset_and_totals(self):
        rows = mix.validate(self.folder, [B, A], self.ref)
        self.assertEqual(rows, self.rows)
        summary = mix.summarize(rows)
        self.assertNotIn(B[0], json.dumps(summary, allow_nan=False))
        self.assertEqual(summary['pairs'], 2)
        self.assertEqual(summary['total']['samples'], 18*N)
        self.assertEqual(summary['paths']['mip']['rows'], 6)
        self.assertEqual(summary['views']['cross']['rows'], 6)
        near = summary['views']['motion']['paths']['near']
        self.assertEqual(near['new'], dict(trial_only=24, color_only=30, normal_only=36, both=42))
        self.assertEqual((near['added'], near['removed'], near['retained']), (132,48,144))
        self.assertEqual(near['trial']['delta_count'], 84)
        self.assertEqual(near['trial']['delta_sum'], 8*84+6)
        self.assertEqual(near['trial']['delta_peak'], 3)
        self.assertEqual(near['base']['peak'], 10)
        for group in (summary['total'], *summary['paths'].values(), *summary['views'].values()):
            self.assertEqual(sum(group['new'].values()), group['added'])
            self.assertEqual(group['trial']['count'], group['retained']+group['added'])
            self.assertEqual(group['base']['count'], group['retained']+group['removed'])
            self.assertEqual(sum(group['bins']), group['samples'])

    def test_mapped_batches(self):
        second = self.folder/'second'
        second.mkdir()
        original(self.ref, [A, C])
        original(second, [B])
        refs = {A:self.ref, C:self.ref, B:second}
        self.assertEqual(mix.validate(self.folder, [B, A], refs), self.rows)
        for source in (self.ref, {B:second}, {B:None, A:self.ref}, {B:self.ref, A:second}):
            with self.assertRaises(ValueError):
                mix.validate(self.folder, [B, A], source)

    def test_overlap_changed_without_moving_counts(self):
        bins = self.rows[0]['bins']
        bins[0] += 1
        bins[9] += 1
        bins[8] -= 1
        bins[1] -= 1
        write(self.folder, 'mix', self.rows)
        self.assertEqual(mix.validate(self.folder, [B, A], None), self.rows)
        with self.assertRaisesRegex(ValueError, 'Reference mismatch'):
            mix.validate(self.folder, [B, A], self.ref)

    def test_distributions_and_integer_types(self):
        for stat in ([0,0,0], [0,7*N,7], [1,255,255], [N,8*N,8], [N,255*N,255]):
            mix.distribution(stat)
        for stat in ([0,1,0], [0,0,1], [1,7,7], [0,8,8], [1,8,9], [1,7*N+2,8], [2,17,10],
                     [1,256,256], [N+1,8*N,8], [True,8,8], [0,0.0,0], [0,0], None):
            with self.subTest(stat=stat), self.assertRaises(ValueError):
                mix.distribution(stat)

    def test_invalid_mixed_rows(self):
        bad_bins = self.rows[0]['bins'].copy()
        bad_bins[0] += 1
        bad_bins[1] -= 1
        for changes in (dict(path='mid'), dict(view='cross'), dict(view=[]), dict(path=1),
                        dict(diffuse=B[0].upper()), dict(normal=B[0]), dict(extra=1),
                        dict(samples=N-1), dict(samples=float(N)), dict(repeat_changed=False),
                        dict(repeat_changed=1), dict(stats=[]), dict(stats=[[0,0,0]]*4),
                        dict(bins=[N]*16), dict(bins=[1]*15), dict(bins=bad_bins),
                        dict(bins=[N]+[False]*15), dict(bins=[N+1,-1]+[0]*14)):
            rows = deepcopy(self.rows)
            rows[0].update(changes)
            write(self.folder, 'mix', rows)
            with self.subTest(change=list(changes)), self.assertRaises(ValueError):
                mix.validate(self.folder, [B, A], None)

    def test_order_duplicate_json_and_symlink(self):
        for pairs in ([], [A,A], [A,B], [B], [(A[0],A[0])], ['ab'], [B,['11',None]]):
            with self.assertRaises(ValueError):
                mix.validate(self.folder, pairs, None)
        for rows in (self.rows[:-1], self.rows+self.rows[:1], [self.rows[1]]+self.rows[1:]):
            write(self.folder, 'mix', rows)
            with self.assertRaises(ValueError):
                mix.validate(self.folder, [B,A], None)
            with self.assertRaises(ValueError):
                mix.summarize(rows)
        src = self.folder/'mix.jsonl'
        src.write_text(src.read_text().replace('{','{"view":"motion",',1))
        with self.assertRaisesRegex(ValueError, 'Invalid JSON'):
            mix.validate(self.folder, [B,A])
        src.rename(self.folder/'target')
        src.symlink_to('target')
        with self.assertRaises(ValueError):
            mix.validate(self.folder, [B,A])

    def test_reference_corruption_and_trial_only_view(self):
        # The third view has no historical reference.
        self.rows[6]['stats'][3][1] += 1
        write(self.folder, 'mix', self.rows)
        mix.validate(self.folder, [B,A], self.ref)
        for changes in (dict(repeat_changed=1), dict(repeat_changed=False), dict(samples=float(N)),
                        dict(removed=True), dict(added=999), dict(path='near'),
                        dict(trial=[0,0,0]), dict(base=[0,0,8])):
            old = deepcopy(self.old['cross'])
            old[1].update(changes)
            write(self.ref, 'cross', old)
            with self.assertRaises(ValueError):
                mix.validate(self.folder, [B,A], self.ref)
        old = deepcopy(self.old['cross'])
        old[1]['trial'][1] += 1
        write(self.ref, 'cross', old)
        with self.assertRaisesRegex(ValueError, 'Reference mismatch'):
            mix.validate(self.folder, [B,A], self.ref)
        for rows in (old[:-1], old+old[:3], old[3:]+old[:3]):
            write(self.ref, 'cross', rows)
            with self.assertRaises(ValueError):
                mix.validate(self.folder, [B,A], self.ref)


if __name__ == '__main__':
    unittest.main()

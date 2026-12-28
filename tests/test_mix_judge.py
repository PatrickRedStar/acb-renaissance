from copy import deepcopy
from itertools import product
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mix_judge as judge

A, B = ('10101010', '11111111'), ('20202020', '22222222')


def fixture(*pairs):
    rows = []
    for pair, view, path in product(pairs, ('motion','cross','test'), ('near','mid','mip')):
        y9 = [3,40,10]
        rows.append(dict(diffuse=pair[0], normal=pair[1], view=view, path=path,
                         samples=196608, stats=[y9[:],y9[:],y9[:],[5,60,12]],
                         bins=[196603]+[0]*7+[2]+[0]*6+[3], repeat_changed=0))
    return rows


def update(rows, pair=A, views=('motion','cross','test'), path='mid', stats=(4,55,11)):
    for row in rows:
        if row['diffuse'] == pair[0] and row['view'] in views and row['path'] == path:
            row['stats'][3] = list(stats)
            row['bins'][0] = 196608-stats[0]
            row['bins'][8] = stats[0]-3


class Comparison(unittest.TestCase):
    def setUp(self):
        self.before = fixture(B,A)
        self.after = fixture(A,B)
        update(self.after)

    def test_matched_subset_and_aggregates(self):
        out = judge.compare(self.before, self.after)
        json.dumps(out, allow_nan=False)
        self.assertEqual((out['selected'], out['pairs']), (1,2))
        self.assertTrue(out['validation']['passed'])
        self.assertEqual(out['items'][0]['total']['vs_previous'], [-3,-15,0])
        mid = out['views']['motion']['paths']['mid']
        self.assertEqual(mid['candidate'], [9,115,12])
        self.assertEqual(mid['vs_y9'], [3,35,2])
        self.assertEqual(mid['pairs_vs_previous']['peak'], dict(better=1, worse=0, equal=1))
        self.assertEqual(out['total']['pairs_vs_y9']['count']['worse'], 2)
        subset = judge.compare(self.before, self.after[:9])
        self.assertEqual(subset['total']['vs_previous'], [-3,-15,0])

    def test_holdout_cannot_select_or_discard(self):
        update(self.after, views=['test'], stats=(6,70,13))
        update(self.after, pair=B, views=['test'], stats=(3,48,10))
        out = judge.compare(self.before, self.after)
        self.assertEqual([x['selected'] for x in out['items']], [True,False])
        self.assertFalse(out['validation']['passed'])
        self.assertEqual(out['validation']['regressed_pairs'], 1)
        self.assertEqual(out['validation']['report']['vs_previous'], [1,10,1])
        with self.assertRaises(ValueError):
            judge.select(out['items'][0]['views'])

    def test_nonaggregate_regression(self):
        update(self.after, pair=B, stats=(3,42,10))
        update(self.after, pair=A, views=['test'], stats=(4,61,11))
        out = judge.compare(self.before, self.after)
        self.assertEqual(out['selected'], 2)
        self.assertLess(out['validation']['report']['vs_previous'][1], 0)
        self.assertFalse(out['validation']['passed'])

    def test_each_training_view_and_each_metric(self):
        for stats in ((5,60,12), (4,61,10), (4,55,13), (6,55,11)):
            changed = deepcopy(self.after)
            update(changed, views=['cross'], stats=stats)
            out = judge.compare(self.before, changed)
            self.assertEqual(out['selected'], 0)
            self.assertFalse(out['validation']['passed'])

    def test_optional_near_and_equal_holdout(self):
        update(self.after, path='near', views=['motion'])
        with self.assertRaisesRegex(ValueError, 'near'):
            judge.compare(self.before, self.after)
        self.assertTrue(judge.compare(self.before,self.after,preserve_near=False)['validation']['passed'])
        update(self.after, views=['test'], stats=(5,60,12))
        self.assertFalse(judge.compare(self.before,self.after,preserve_near=False)['validation']['passed'])

    def test_near_checks_histogram_and_single_map(self):
        for field in ('histogram', 'normal'):
            rows = deepcopy(self.after)
            if field == 'histogram':
                for i, d in ((15,-1), (8,-1), (10,1), (13,1)):
                    rows[0]['bins'][i] += d
            else:
                rows[0]['stats'][2][1] += 1
            with self.assertRaisesRegex(ValueError, 'near'):
                judge.compare(self.before, rows)

    def test_incomplete_duplicate_or_changed_source(self):
        for rows in ([], self.after[:-1], self.after+self.after[:1], fixture(('ffffffff','00000000'))):
            with self.assertRaises(ValueError):
                judge.compare(self.before, rows)
        self.after[7]['stats'][0][1] += 1
        with self.assertRaisesRegex(ValueError, 'y9'):
            judge.compare(self.before, self.after, preserve_near=False)


if __name__ == '__main__':
    unittest.main()

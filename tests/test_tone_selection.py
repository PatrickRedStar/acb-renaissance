import json
from pathlib import Path
import unittest

import tone_selection as select
import tone_review as review
from test_mix_judge import fixture, update, A


class Calibration(unittest.TestCase):
    def test_require_the_release_measurements(self):
        rows=fixture(A)
        controls={select.mix.checked(r):dict(base=r['stats'][0],trial=r['stats'][3],added=2,removed=0)
                  for r in rows if r['view']!='test'}
        self.assertEqual(len(review.verify(rows,controls)),3)
        next(iter(controls.values()))['added']=3
        with self.assertRaises(ValueError):
            review.verify(rows,controls)
        with self.assertRaises(ValueError):
            review.verify(rows[1:],controls)

    def test_original_and_result_must_match_for_both_roles(self):
        pair=dict(diffuse=A[0],normal=A[1])
        values=dict(diffuse=['a','b'],normal=['c','d'])
        first=review.signature(pair,values.get)
        for role in values:
            for i in range(2):
                values[role][i]+='1'
                self.assertNotEqual(review.signature(pair,values.get),first)
                values[role][i]=values[role][i][:1]

    def item(self, change=True):
        before,after = fixture(A),fixture(A)
        if change:
            update(after,views=['cross'])
        return select.judge.compare(before,after)['items'][0]

    def test_strict_on_all_nine_cells(self):
        self.assertFalse(select.eligible(self.item(False)))
        self.assertTrue(select.eligible(self.item()))
        for metric in range(3):
            item=self.item()
            item['views']['test']['paths']['near']['vs_previous'][metric]=1
            self.assertFalse(select.eligible(item))
        del item['views']['test']['paths']['near']
        with self.assertRaises(ValueError):
            select.eligible(item)

    def test_path_selection(self):
        item=self.item()
        self.assertEqual(select.scope(item,False),'all')
        with self.assertRaises(ValueError):
            select.scope(item,True)
        paths=item['views']['test']['paths']
        paths['near']['previous'][0]=3
        self.assertEqual(select.scope(item,False),'mips')
        paths['near']['previous'][0]=5
        for key in ('mip','mid'):
            paths[key]['previous'][0]=3
        self.assertEqual(select.scope(item,False),'near')
        self.assertEqual(select.scope(item,True),'all')

    def test_policy_matches_evidence(self):
        root=Path(__file__).resolve().parents[1]
        rows=json.loads((root/'docs/tone-01.json').read_text())['items']
        extra=json.loads((root/'docs/coarse-01.json').read_text())['items']
        self.assertEqual(len(rows),15)
        self.assertEqual(len(extra),8)
        self.assertEqual(len({r['diffuse'] for r in rows+extra}),23)
        self.assertTrue(all(max(r['total']['vs_previous'])<=0 for r in extra))
        rows+=extra
        policy=json.loads((root/'tools/reliefpack/tone_selection.json').read_text())
        self.assertEqual(len(policy),len(rows))
        self.assertEqual(policy,{r['signature']:r['mode'] for r in rows})
        self.assertTrue(all(r['total']['vs_previous'][0]<0 for r in rows))


if __name__=='__main__':
    unittest.main()

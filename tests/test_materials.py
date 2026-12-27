"""Profile coverage with synthetic snapshots only."""
from pathlib import Path
import sys
import unittest
from unittest.mock import patch
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import materials

def call(vs='4d76bef0',ps='4ed5e883',count=76,mask=3,normal='d8486d16'):
    return (5,count,vs,ps,mask,normal,'9f798707','00000000')

class Profiles(unittest.TestCase):
    def test_collection_counts_distinct_captures(self):
        a=((1,1,b'a'),[call()],0)
        b=((1,2,b'b'),[call(vs='3ca97557')],1)
        with patch.object(materials,'frame_rows',side_effect=[a,b,a]):
            out=materials.aggregate([1,2,3],target='2560x1440',collection=True)
        self.assertEqual((out['snapshots'],out['incomplete'],out['candidates']),(2,1,2))
        p=out['profiles']['9f798707']
        self.assertEqual((p['complete_candidates'],p['complete_frames']),(1,1))
        self.assertEqual(p['vs'],{'4d76bef0':1,'3ca97557':1})
    def test_partial(self):
        rows=[call(),call(vs='3ca97557'),call(vs='00000000'),call(ps='8317b8b3'),
              call(count=769),call(mask=2),call(normal='00000000')]
        with patch.object(materials,'frame_rows',return_value=((51,9,b'1'),rows,2)):
            out=materials.aggregate([1,1])
        self.assertEqual((out['snapshots'],out['indexed'],out['missing_rows']),(1,7,2))
        self.assertEqual(out['frames_with_candidates'],1)
        self.assertEqual(out['candidate_count_histogram'],{2:1})
        r=out['profiles']['9f798707']
        self.assertEqual(r['bound'],5)
        self.assertEqual(r['common_triangles'],{76:2})
        self.assertEqual((r['other_vs'],r['other_ps'],r['over_limit']),(1,1,1))
        self.assertEqual(out['candidates'],2)
    def test_guards(self):
        with patch.object(materials,'frame_rows',side_effect=[((1,1,b'a'),[call()],0),
                                                               ((1,1,b'b'),[call()],0)]):
            with self.assertRaises(ValueError):materials.aggregate([1,2])
        with self.assertRaises(ValueError):materials.aggregate([])

if __name__=='__main__':unittest.main()

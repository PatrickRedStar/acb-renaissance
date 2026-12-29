"""Small synthetic lists. Never open game data."""
import gzip
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parent))
import trim_calls as tc

A,B = tc.PAIRS


def row(i,d=A,k=0x402,n=76,vs='4d76bef0',ps='4ed5e883',mask=3):
    return (f'{i} тр {n} d a 402 {k:x} ps {ps} vs {vs} RT 0 640x480 сост 15 0 {mask:x} 0 текст '
            + ' '.join([tc.PAIRS[d],d]+['0']*14)+'\n')


class TrimCalls(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root=Path(temp.name)
        self.cfg=tc.criteria()

    def store(self,rows,name='example',lost=0):
        dest=self.root/(name+'.draws.gz')
        with gzip.open(dest,'wt',encoding='utf-8-sig') as f:
            f.write(f'кадр 10 рисований {len(rows)+lost}\n')
            f.writelines(rows)
        return dest

    def test_select(self):
        sample=[row(0),row(1,k=0),row(2,k=2),row(3,ps='0'),row(4,vs='0'),
                row(5,n=self.cfg['max_faces']+1),row(6,mask=2),row(7,B,n=160,vs='3ca97557')]
        files=[self.store(sample,lost=1), self.store(sample,'same',1),self.store([row(0,B)],'next')]
        out=tc.census(files,self.cfg)
        self.assertNotIn('example',json.dumps(out))
        self.assertEqual((out['snapshots'],out['duplicates'],out['missing_rows']),(2,1,1))
        self.assertEqual(out['strict_frames_with_both'],1)
        self.assertEqual(out['strict']['calls'],3)
        r=out['profiles'][A]
        self.assertEqual([r[k] for k in ('bound','other_topology','unknown_ps','unknown_vs','over_limit')],[5,1,1,1,1])
        self.assertEqual((r['strict_candidates'],r['legacy_candidates'],r['strict_complete_frames']),(1,1,0))
        self.assertEqual(out['profiles'][B]['strict_complete_frames'],1)
        prior=tc.materials.aggregate(files,collection=True)
        for k,r in out['profiles'].items():
            for field in ('bound','frames','candidates','complete_candidates','other_ps','other_vs','over_limit'):
                self.assertEqual(r[field],prior['profiles'][k][field])

    def test_caps(self):
        cap=self.cfg['max_faces']
        p=self.store([row(0,n=cap),row(1,n=0),row(2,k=0x502),row(3,ps='90aab900')])
        r=tc.census([p],self.cfg)['profiles'][A]
        self.assertEqual((r['over_limit'],r['other_topology'],r['other_ps']),(1,1,1))
        self.assertEqual(r['strict_common_triangles'],{str(cap):1})
        self.assertEqual(tc.division(28,self.cfg),48)
        self.assertEqual(tc.division(216,self.cfg),16)

    def test_invalid(self):
        for bad in ([row(0),row(0)],[row(1)],[row(0,mask=65536)]):
            with self.assertRaises(ValueError):
                tc.census([self.store(bad)],self.cfg)


if __name__=='__main__':
    unittest.main()

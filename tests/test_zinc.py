"""Synthetic event/control tables and slot usage."""
from itertools import product
from pathlib import Path
import sys
import unittest
from unittest.mock import patch
from types import SimpleNamespace
import tempfile

sys.path.insert(0,str(Path(__file__).resolve().parent))
import zinc_lab as z
import zinc_replay
import zinc_calls as calls
from test_lineage import fnv


def record():
    return [dict(light=l,view=v,path=p,channel=k,changed=[0]*3,vs_initial=0,
                 stats=[[0,0,0] for _ in range(3)],bins=[z.SAMPLES]+[0]*7)
            for l,v,p,k in product(range(4),range(4),range(8),range(3))]


class Zinc(unittest.TestCase):
    def test_sweeps(self):
        rows=record()
        rows[2].update(changed=[0,1,1],vs_initial=1,stats=[[0,0,0],[1,8,8],[0,0,0]],
                       bins=[z.SAMPLES-1,0,1,0,0,0,0,0])
        report=z.describe(rows)
        self.assertEqual(report['active']['sweeps'],96)
        self.assertEqual(report['active']['vs_initial']['removed'],1)
        self.assertEqual(report['active']['vs_initial']['better'],1)
        self.assertEqual(report['fixed_mip']['combined']['vs_initial']['removed'],0)
        self.assertEqual(report['fixed_uv']['direct_specular']['initial'],[0,0,0])
        self.assertFalse(report['regressions'])
        rows[2]['vs_initial']=0
        with self.assertRaises(ValueError):
            z.validate(rows)

    def test_bad_rows(self):
        for mutation in (lambda r:r.pop(),lambda r:r.reverse(),
                         lambda r:r[-1].update(changed=[0,1,0]),
                         lambda r:r[9].update(vs_initial=1),
                         lambda r:r[0].update(light=True),
                         lambda r:r[5].update(bins=[0]*8),
                         lambda r:r[3]['stats'].__setitem__(1,[1,7,7])):
            records=record()
            mutation(records)
            with self.assertRaises(ValueError):
                z.validate(records)

    def test_archive(self):
        # Names of synthetic sampler slots, not a game program.
        with tempfile.TemporaryDirectory() as loc:
            blob=b'my fake test'
            name=fnv(blob)
            (Path(loc)/(name+'.ps')).write_bytes(blob)
            counts={('bound',name,'2'):4,('bound',name,'3'):9,('bound','00000000','1'):3}
            result=SimpleNamespace(stdout=b'ps_3_0\ntexld local, uv, s1\ntexld local, uv, s12\n')
            with patch.object(calls.subprocess,'run',return_value=result):
                self.assertEqual(calls.program_reads(counts,Path(loc)),dict(unknown=3,s1=9,unused=4))

    def test_replay(self):
        rows=[dict(projection=v,path=2,light=l,stats=[[0,0,0] for _ in range(4)],
                   changed=[0]*4,bins=[z.mix.SAMPLES]+[0]*15) for v,l in product(range(4),range(3))]
        prior=dict(sweeps=[dict(path='transition',light=zinc_replay.LIGHTS[r['light']],
            projection=z.PROJECTIONS[r['projection']],stats=r['stats'],changed=r['changed']) for r in rows])
        self.assertEqual(len(zinc_replay.compare(prior,rows)),12)
        rows[0]['changed']=[0,1,0,0]
        with self.assertRaises(ValueError):
            zinc_replay.compare(prior,rows)


if __name__=='__main__':
    unittest.main()

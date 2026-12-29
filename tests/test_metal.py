"""Independent fake counters, no copied shader text or images."""
from copy import deepcopy
from itertools import product
from pathlib import Path
import sys
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parent))
import cliff_lab
import cliff_sweep as chart
import metal_lab as metal
from test_atlas_mix import sample


def rows():
    return [dict(projection=a,path=b,light=c,changed=[0]+[int(b!=3)]*3,
                 stats=[[0,0,0] for _ in range(4)],bins=[metal.mix.SAMPLES]+[0]*15)
            for a,b,c in product(range(4),range(4),range(3))]


class Metal(unittest.TestCase):
    def test_histogram(self):
        r=rows()
        r[0]['bins'][0]-=1
        r[0]['bins'][8]+=1
        r[0]['stats'][3]=[1,8,8]
        result=metal.summary(r)
        self.assertEqual((result['active']['added'],result['active']['rows']),(1,36))
        self.assertEqual(result['tail']['changed'],[0]*4)
        r[0]['changed'][3]=0
        with self.assertRaises(ValueError):
            metal.validate(r)

    def test_invalid_sweeps(self):
        for mutation in [lambda r:r.pop(),lambda r:r.reverse(),
                         lambda r:r[-1]['changed'].__setitem__(1,1),
                         lambda r:r[0]['stats'].__setitem__(3,[1,8,8]),
                         lambda r:r[0]['bins'].__setitem__(0,0),
                         lambda r:r[0].update(projection=False),
                         lambda r:r[0].update(changed=[0,0,0,999999])]:
            r=rows()
            mutation(r)
            with self.assertRaises(ValueError):
                metal.validate(r)

    def test_whole_chart(self):
        tiles=[dict(row=i//8,col=i%8,bins=[chart.N-1,0,1,0,0,0,0,0],
                    stats=[[0,0,0],[1,8,8],[0,0,0]]) for i in range(32)]
        chart.validate(tiles)
        report=chart.total(tiles)
        self.assertEqual(report['vs_initial']['removed'],32)
        self.assertEqual(report['vs_base']['same'],32)
        for t in (tiles[:-1],list(reversed(tiles)),[dict(tiles[0],col=1)]+tiles[1:]):
            with self.assertRaises(ValueError):
                chart.validate(t)
        tiles[0]['bins'][2]=0
        with self.assertRaises(ValueError):
            chart.validate(tiles)

    def test_control_intersection(self):
        r=[sample('cd433d35',v,p,8) for v,p in product(metal.mix.VIEWS,metal.mix.PATHS)]
        other=deepcopy(r)
        other[1]=sample('cd433d35',other[1]['view'],other[1]['path'],10)
        cliff_lab.isolate(r,other)
        other[0]=sample('cd433d35',other[0]['view'],other[0]['path'],10)
        with self.assertRaises(ValueError):
            cliff_lab.isolate(r,other)
        other=deepcopy(r)
        other[2]=sample('cd433d35',other[2]['view'],other[2]['path'],12)
        with self.assertRaises(ValueError):
            cliff_lab.isolate(r,other)


if __name__=='__main__':
    unittest.main()

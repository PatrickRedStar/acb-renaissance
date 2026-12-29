"""Synthetic --materials summaries only. No rendering, assets or device."""
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parent))
import tone_light as t


def sample(n=2):
    out={}
    for i,(name,vec) in enumerate(t.LIGHTS.items()):
        entries,panels,batches={},{},[]
        for j in range(n):
            key=f'{2*j:08x}'
            entries[key]=dict(normal=f'{2*j+1:08x}',changed=['diffuse'],
                              mip0_changed=['diffuse'] if j%2 else [])
            panels[key]=[]
            for view,path in t.GRID:
                next_=[2,20,11] if path=='near' and j%2==0 else [1,15,12]
                panels[key].append(dict(view=view,path=path,y9=[0,5,5],
                                        previous=[2,20,11],next=next_))
        for j in range(0,n,15):
            count=min(n-j,15)
            batches.append(dict(fixture=f'{i*10000+j:064x}',pairs=count,probes_each=count*3072,
                                old_seconds=1.5,new_seconds=2.2))
        out[name]=dict(direction=list(vec),changes=entries,panels=panels,batches=batches)
    return out


class TestReport(unittest.TestCase):
    def test_match(self):
        report=t.summarize(sample(),2)
        combined=report['combined']['total']
        self.assertEqual(combined['trials'],36)
        self.assertEqual(combined['y9'],[0,180,5])
        self.assertEqual(combined['previous'],[72,720,11])
        self.assertEqual(combined['next'],[42,570,12])
        self.assertEqual(combined['trials_vs_previous']['count'],dict(better=30,equal=6,worse=0))
        self.assertEqual(combined['pairs_vs_previous']['peak']['worse'],2)
        self.assertEqual(report['directions']['high']['total']['trials'],18)
        self.assertEqual(report['combined']['mip0_changed']['trials'],18)
        self.assertEqual(report['keys']['00000000']['trials'],18)
        self.assertEqual(report['mip0_unchanged'],1)
        self.assertNotIn('fixture',json.dumps(report,allow_nan=False))

    def test_partitions(self):
        self.assertEqual(t.summarize(sample(43),43)['combined']['total']['pairs'],43)
        g=t.summarize(sample(1))['combined']['mip0_changed']
        self.assertIsNone(g['next'])
        self.assertEqual(g['trials'],0)
        with self.assertRaises(ValueError):
            t.summarize(sample(),43)

    def test_failures(self):
        for edit in [
            lambda d:d.pop('high'),
            lambda d:d['reverse']['changes'].pop('00000000'),
            lambda d:d['high']['panels'].pop('00000002'),
            lambda d:d['high']['panels']['00000000'].pop(),
            lambda d:d['high']['panels']['00000000'][0].update(view='cross'),
            lambda d:d['high']['panels']['00000000'][0].update(next=[0,0,0]),
            lambda d:d['reverse']['panels']['00000002'][1].update(next=[2,5,11]),
            lambda d:d['reverse']['panels']['00000002'][1].update(next=[False,0,0]),
            lambda d:d['high']['batches'][0].update(probes_each=3072),
            lambda d:d['high']['batches'][0].update(fixture='0'*64),
            lambda d:d['high']['batches'][0].update(old_seconds=float('inf')),
            lambda d:[v['changes']['00000000'].update(changed=['normal']) for v in d.values()],
            lambda d:[v['changes']['00000000'].update(normal='00000003') for v in d.values()],
        ]:
            with self.subTest(edit=edit),self.assertRaises(ValueError):
                data=sample()
                edit(data)
                t.summarize(data)

    def test_duplicate(self):
        with tempfile.TemporaryDirectory() as tmp:
            file=Path(tmp)/'synthetic.json'
            file.write_text('{"reverse":1,"reverse":2}')
            with self.assertRaises(ValueError):
                t.read(file)


if __name__=='__main__':
    unittest.main()

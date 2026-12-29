"""Small fixtures, no game assets or GPU."""
import json
from pathlib import Path
import tempfile
import unittest
import pack_matrix as m

class TestMatrix(unittest.TestCase):
    def setUp(self):
        temp=tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root=Path(temp.name)
        self.rows=[dict(diffuse='%08x'%(2*i),normal='%08x'%(2*i+1),kind='stone',frames=i%2)
                   for i in range(32)]
        self.meta=dict(pairs=self.rows,summary=dict(files=64,pairs=32,observed=16))
        (self.root/'pack.json').write_text(json.dumps(dict(files={'%08x.tex'%i:{} for i in range(64)})))
    def groups(self):
        (self.root/'materials.json').write_text(json.dumps(self.meta))
        return list(m.batches(self.root))
    def test_partition(self):
        groups=self.groups()
        self.assertEqual(list(map(len,groups)),[15,1,15,1])
        self.assertTrue(all(r['frames'] for g in groups[:2] for r in g))
        self.assertCountEqual([r for g in groups for r in g],self.rows)
        self.meta['pairs'][0]['diffuse']='00000001'
        with self.assertRaises(ValueError):self.groups()
    def test_validate(self):
        r=self.rows[0]
        record=dict(diffuse=r['diffuse'],normal=r['normal'],pixels=512**2,tail_mip=2,
               lit_changed=2000,color_changed=5,xy_changed=3500,peak=10,lit_rgb_mae=1.5,
               alpha_changed=0,repeat_changed=0,far_changed=0)
        ppm=self.root/'pair-00000000.ppm'
        with ppm.open('wb') as f:
            f.write(b'P6\n1024 512\n255\n')
            f.truncate(16+1024*512*3)
        text='probes=3072 fixed_BGRA=0,5,0,9\nPASS pack\n'
        def parse(log=text,**kw):
            (self.root/'run.log').write_text(log)
            (self.root/'pack-results.jsonl').write_text(json.dumps(dict(record,**kw))+'\n')
            return m.measurements(self.root,[r],dict(cases=[dict(tail=2)]))
        self.assertEqual(parse()['fixed_BGRA'],[0,5,0,9])
        for bad in (text+text,text.replace('3072','3071'),text.replace('PASS','FAIL')):
            with self.assertRaises(ValueError):parse(bad)
        for k in ('alpha_changed','far_changed','repeat_changed','tail_mip','pixels'):
            with self.assertRaises(ValueError):parse(**{k:1})
        for k in ('xy_changed','lit_changed','color_changed'):
            with self.assertRaises(ValueError):parse(**{k:0})
        with self.assertRaises(ValueError):parse(normal='10000001')
        ppm.write_bytes(b'wrong')
        with self.assertRaises(ValueError):parse()

if __name__=='__main__':
    unittest.main()

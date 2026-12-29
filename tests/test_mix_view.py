import json
from hashlib import sha256
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import mix_view as v


def fixture(root, source='a', amount=8):
    d=root/'mix-01'
    d.mkdir(parents=True)
    cases,rows=[],[]
    for pair in v.PAIRS:
        cases.append({role:dict(key=key,role=role,width=512,height=512,format='DXT5',levels=10,
                                original_sha256=source*64) for key,role in zip(pair,('diffuse','normal'))})
        for view in v.m.VIEWS:
            for path in v.m.PATHS:
                rows.append(dict(diffuse=pair[0],normal=pair[1],view=view,path=path,
                                 samples=v.m.SAMPLES,stats=[[1,amount,amount]]*4,
                                 bins=[v.m.SAMPLES-1]+[0]*14+[1],repeat_changed=0))
    stamp=dict(schema=1,rows=18,probes=6144)
    for k,name,s in [('inputs','inputs.json',json.dumps(dict(cases=cases,side=512,layer_sha256='a'*64))),
                     ('motion','mix.jsonl','\n'.join(map(json.dumps,rows))),('shots','pack-results.jsonl','{}')]:
        (d/name).write_text(s)
        stamp[k]=sha256(s.encode()).hexdigest()
    (d/'verified-mix.json').write_text(json.dumps(stamp))
    return root


class TestView(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        self.old=fixture(self.root/'old')

    def test_self_contained(self):
        data=v.compare(self.old,fixture(self.root/'new'))
        self.assertEqual(v.total(next(iter(data.values())),1),[(9,72,8)]*3)
        html=v.render(data)
        self.assertEqual(html.count('<article>'),6)
        self.assertEqual(html.count('<table>'),6)
        self.assertNotRegex(html,r'https?:|@@|<script')
        self.assertNotIn(str(self.root),html)

    def test_mismatch(self):
        for other in (fixture(self.root/'alt','b'),fixture(self.root/'bad',amount=9)):
            with self.assertRaises(ValueError):
                v.compare(self.old,other)

    def test_tampering(self):
        (self.old/'mix-01'/'mix.jsonl').write_text('')
        with self.assertRaises(ValueError):
            v.read(self.old)


if __name__=='__main__':
    unittest.main()

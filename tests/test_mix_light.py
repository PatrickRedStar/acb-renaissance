"""Small independent synthetic checks for the --materials path."""
from copy import deepcopy
from pathlib import Path
import struct
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parent))
import mix_light as light


def sample(bits=0, path='near'):
    bins=[0]*16
    bins[0]=light.mix.SAMPLES-1
    bins[bits]+=1
    stats=[[1,8,8] if bits & 1<<b else [0,0,0] for b in range(4)]
    return dict(diffuse='1200000a',normal='4300000b',path=path,view='motion',samples=light.mix.SAMPLES,
                repeat_changed=0,stats=stats,bins=bins)


class TestLight(unittest.TestCase):
    def test_batch(self):
        rows=[dict(diffuse=f'{i*2:08x}',normal=f'{i*2+1:08x}') for i in range(44)]
        old={k+'.tex':dict(source=k,result=k,bytes=100) for r in rows for k in light.mm.key(r)}
        new=deepcopy(old)
        for i,r in enumerate(rows[:43]):
            new[r['normal' if i%2 else 'diffuse']+'.tex']['result']='other'
        jobs=light.select_materials([rows],old,new)
        self.assertEqual(list(map(len,jobs)),[15,15,13])
        self.assertEqual(sum(jobs,[]),rows[:43])
        with self.assertRaises(ValueError):
            light.select_materials([rows],old,old)
        new['00000001.tex']['source']='different'
        with self.assertRaises(ValueError):
            light.select_materials([rows],old,new)

    def test_one_map(self):
        for role,changed,other in [('diffuse',10,4),('normal',12,2)]:
            out=light.compare_motion(sample(),sample(changed),[role],[role])
            self.assertEqual(out['next'],[1,8,8])
            for bad in (other,1):
                with self.assertRaises(ValueError):
                    light.compare_motion(sample(),sample(bad),[role],[role])
            with self.assertRaises(ValueError):
                light.compare_motion(sample(),sample(changed),[role],[])
            light.compare_motion(sample(path='mid'),sample(changed,'mid'),[role],[])

    def test_mip(self):
        with tempfile.TemporaryDirectory() as td:
            a,b=(Path(td)/p for p in ('a','b'))
            head=struct.pack('<4sII4sI',b'HD01',4,4,b'DXT1',2)
            a.write_bytes(head+b'x'*16)
            b.write_bytes(head+b'x'*8+b'y'*8)
            self.assertFalse(light.mip_changed(a,b))
            b.write_bytes(head+b'y'*16)
            self.assertTrue(light.mip_changed(a,b))
            b.write_bytes(head+b'y'*7)
            with self.assertRaises(ValueError):
                light.mip_changed(a,b)

    def test_repeat(self):
        changed=sample(10)
        changed['repeat_changed']=1
        with self.assertRaises(ValueError):
            light.compare_motion(sample(),changed,['diffuse'],['diffuse'])


if __name__=='__main__':
    unittest.main()

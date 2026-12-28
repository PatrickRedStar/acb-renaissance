"""Small synthetic drawlists. No game inputs or render processes."""
import gzip
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parent))
import zinc_calls as zinc


def draw(i,keys,ps=zinc.SHARED,vs=0x3ca97557,mask=None,rt='old',kind=0x402):
    if mask is None:
        mask = sum(1<<j for j in keys)
    slot_data = ' '.join(f'{keys.get(j,0):08x}' for j in range(16))
    return (f'{i} тр 13 d 2 0 {kind:04x} ps {ps:08x} vs {vs:08x} RT {rt} 2 '
            f'сост 5 1 {mask:04x} 9 текст {slot_data}\n')


class Calls(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def store(self,rows,n,name='private'):
        with gzip.open(self.root/(name+'.draws.gz'),'wt',encoding='utf-8-sig') as f:
            f.write(f'кадр 2 рисований {n}\n')
            f.writelines(rows)

    def test_mask_and_dedup(self):
        pair = {0:zinc.NORMAL,1:zinc.COLOUR}
        rows = [draw(0,{**pair,2:0xabcdef12},mask=3),
                draw(2,pair,ps=0,kind=1),draw(3,{**pair,2:0},vs=0),
                draw(4,{**pair,2:zinc.WET[2]}),draw(5,pair,mask=2),
                draw(6,{4:zinc.NORMAL,9:zinc.COLOUR}),draw(7,pair,mask=0)]
        self.store(rows,8)
        self.store(rows,8,'duplicate')
        r = zinc.inspect(self.root)
        self.assertEqual((r['snapshots'],r['duplicates'],r['calls'],r['unrecorded']),(1,1,4,1))
        self.assertEqual((r['indexed_triangles_calls'],r['unknown_ps'],r['unknown_vs']),(3,1,1))
        self.assertNotIn('abcdef12',str(r))
        self.assertNotIn('private',str(r))
        self.assertEqual(r['s2'],dict(unmarked_nonzero=1,unmarked_zero=1,tagged_zero=1,aea32aa1=1))
        self.assertEqual(r['uses'],dict(canonical=4,both_other_slots=1,colour_only_tagged=1))
        self.assertEqual(r['following']['roof']['unrecorded'],1)
        self.assertEqual(r['wet_s2_calls'],dict(roof=1))

    def test_reflection(self):
        triple = dict(enumerate(zinc.WET))
        reflection = {0:zinc.WET[2],4:zinc.WET[1]}
        roof = {0:zinc.NORMAL,1:zinc.COLOUR}
        rows = [draw(0,triple,vs=zinc.WET_VS),
                draw(1,reflection,ps=zinc.REFLECT,vs=zinc.WET_VS),
                draw(2,roof),draw(3,reflection,ps=zinc.REFLECT,rt='wrong'),
                draw(4,triple,vs=zinc.WET_VS)]
        self.store(rows,5)
        r = zinc.inspect(self.root)
        self.assertEqual(r['shared_ps_calls'],dict(roof=1,wet_triple=2))
        self.assertEqual(r['following']['wet_triple'],dict(matched=1,end_of_frame=1))
        self.assertEqual(r['following']['roof'],dict(other_reflection=1))
        self.assertEqual(r['roof_with_film_ps_vs'],0)
        ref = dict(snapshots=1,unrecorded=0,pairs={'e8a3f3e4':
            dict(frames=1,calls=1,indexed_triangles_calls=1,ps_vs_calls={'8fcb8f22/3ca97557':1})})
        self.assertEqual(r,zinc.inspect(self.root,ref))
        ref['unrecorded']=1
        with self.assertRaises(ValueError):
            zinc.inspect(self.root,ref)

    def test_reject(self):
        for rows in ([draw(1,{}),draw(0,{})],[draw(2,{})],[draw(1,{},mask=65536)]):
            self.store(rows,2)
            with self.assertRaises(ValueError):
                zinc.inspect(self.root)


if __name__=='__main__':
    unittest.main()

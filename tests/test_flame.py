"""Transparent orange texels must add nothing; opaque black-backed sheets must not change."""
import math, re, sys, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'next/flame'))
from apply import NEW, OLD, compile_ps, patched

def cover(rgb,alpha,mode,expr):
    """Coverage of one layer at sheet brightness 1, reading the shader's own line."""
    s=sum(a*b for a,b in zip(rgb,(.45,.4,.15)))
    term=re.fullmatch(r'op \*= J\.w > 1\.5 \? c\.w\*m\.w : (c\.w|1);',expr)[1]
    return (1-math.exp(-2.6*s))*(alpha if mode==2 or term=='c.w' else 1)

class Flame(unittest.TestCase):
    def test_background(self):
        orange=(1,.504,.066)
        self.assertGreater(cover(orange,0,1,OLD),.7)
        self.assertEqual(cover(orange,0,1,NEW),0)
        self.assertEqual(cover((.8,.5,.2),1,1,NEW),cover((.8,.5,.2),1,1,OLD))
        self.assertEqual(cover(orange,.4,2,NEW),cover(orange,.4,2,OLD))
    def test_compiles_and_differs(self):
        before,after=patched(ROOT/'upstream/gfx/ao')
        for define in ('','#define NOSOFT \n'):
            a,b=compile_ps(before,define),compile_ps(after,define)
            self.assertEqual((b[0],b[-1]),(0xffff0300,0xffff))
            self.assertNotEqual(a,b)
if __name__=='__main__': unittest.main()

"""Transparent orange texels must add nothing; opaque black-backed sheets must not change."""
import math, re, subprocess, sys, tempfile, unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'next/flame'))
from apply import HEAD, NEW, OLD, STATE, asked, compile_ps, patched

def cover(rgb,alpha,mode,expr):
    """Coverage of one layer at sheet brightness 1, reading the shader's own line."""
    s=sum(a*b for a,b in zip(rgb,(.45,.4,.15)))
    term=re.fullmatch(r'op \*= J\.w > 1\.5 \? c\.w\*m\.w : (c\.w|1);',expr)[1]
    return (1-math.exp(-2.6*s))*(alpha if mode==2 or term=='c.w' else 1)

ONE,SRCCOLOR,INVSRCCOLOR,SRCALPHA,INVSRCALPHA,INVDESTCOLOR=2,3,4,5,6,10
def modes(expr,on=1):
    """The mode picked for every blend state, by the C code itself: {(op, src, dst): mode}."""
    code='#include <stdio.h>\n#include "blend.h"\n#define D3DBLEND_ONE 2\n#define D3DBLEND_SRCALPHA 5\nint main(void){(void)flameBlend;unsigned long on=%d;for(unsigned long op=1;op<6;op++)for(unsigned long sb=1;sb<18;sb++)for(unsigned long db=1;db<18;db++){(void)on;%s printf("%%lu %%lu %%lu %%d\\n",op,sb,db,add);}}'%(on,expr)
    with tempfile.TemporaryDirectory() as t:
        subprocess.run(['clang','-std=c11','-Wall','-Wextra','-Werror','-I',ROOT/'next/flame','-x','c','-','-o',t+'/m'],input=code.encode(),check=True,timeout=60)
        return {(o,a,b):m for o,a,b,m in (map(int,l.split()) for l in subprocess.check_output([t+'/m'],text=True,timeout=20).splitlines())}

def square(src,dst,mode):
    """Does an empty texel change the screen? The shader gives nothing when added, else flame colour with alpha 0."""
    if mode: return False
    return not(src==SRCALPHA and dst in(ONE,INVSRCALPHA))

class Flame(unittest.TestCase):
    def test_unknown_blend_is_left_to_the_game(self):
        new=modes('int add = flameBlend(on, op, sb, db);'); old=modes(STATE)
        for src,dst in ((INVDESTCOLOR,ONE),(ONE,INVSRCCOLOR),(ONE,INVSRCALPHA)):
            self.assertTrue(square(src,dst,old[1,src,dst]))      # the torch at the blueprints
            self.assertEqual(new[1,src,dst],-1)
        self.assertEqual({k:m for k,m in new.items() if m>=0},{(1,ONE,ONE):1,(1,SRCALPHA,ONE):2,(1,SRCALPHA,INVSRCALPHA):0})
        for (op,src,dst),m in new.items():
            if m>=0: self.assertFalse(square(src,dst,m)); self.assertEqual(m,old[op,src,dst])
        self.assertEqual(set(modes('int add = flameBlend(on, op, sb, db);',0).values()),{0})
    def test_the_game_draws_before_any_state_changes(self):
        fire=(ROOT/'upstream/gfx/fire.h').read_text(); text=asked(fire); body=text[text.index(HEAD):]
        leave=body.index('if (add < 0)')
        self.assertLess(leave,body.index('busy = 1')); self.assertIn('return 0; }',body[leave:body.index('const Frk *q')])
        self.assertNotRegex(body[:leave],r'IDirect3DDevice9_Set')
        with self.assertRaises(ValueError): asked(text)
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

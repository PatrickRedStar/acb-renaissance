#!/usr/bin/env python3
"""The rule of the holds layer: in any shadow under the ledge the stronger outer border of an edge never loses contrast."""
import math,random,sys
from pathlib import Path
sys.dont_write_bytecode=True; sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'next/holds'))
from make import LIP,UNDER,FRONT,PALE,choose
r=random.Random(1); seen=set()
border=lambda e,a,b:max(abs(math.log2(e/a)),abs(math.log2(e/b)))
for _ in range(20000):
    e,a,b,f=(math.exp(r.uniform(-4,-.2)) for _ in range(4)); out=r.uniform(.02,.6)
    how=choose(e-.005,a-.005,b-.005,f-.005,out); seen.add(how)
    assert not (how&FRONT and how&PALE) and not (how&LIP and not how&UNDER)
    for shadow in ((1,) if out<.05 else (1,.7,.45,.2)):
        w=b*shadow; new=border(e*(1.34 if how&LIP else 1),a,w*(.76 if how&UNDER else 1))
        assert new>=border(e,a,w)-1e-6,(how,e,a,b,shadow)
assert {0,UNDER,FRONT,PALE,LIP|UNDER}<=seen
assert choose(None,.2,.2,.2,.1)==0 and choose(.2,None,None,None,.1)==0
print('holds rule OK')

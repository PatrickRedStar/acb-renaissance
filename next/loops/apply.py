"""No melted loops on a wall seen close by at a sharp angle.

The ray slides along the fine grain of the height map, and a few texels of the picture stretch over every grain: plaster
looked like melted wax. The sharper the angle, the smoother the level of the height map the ray now reads: joints and
stones stay, the grain is left to the normal map. Straight on nothing changes.
Where one material shows through another, the share of the depths comes from level 6 of the two colour maps, 32 texels to a
tile of 2048, not from every grain of their alphas. The colours are still mixed by the game, grain by grain.
The numbers come from constants the program already has: c213.w is 6 (WLOC), c215.y is 1.8, c221.w is 1. There is no free register:
c212 belongs to the light of the lamps."""
from pathlib import Path
SIX,GROW,ONE='SW(0x20000000 | 213, WW)','SW(0x20000000 | 215, YY)','SW(c1 | NEG, WW)'      # level of the share; levels of height per unit of 1/cos over 1
WALLS=[('OP2(6, S | mZ, SW(S, ZZ))\n','OP2(6, S | mZ, SW(S, ZZ)) OP3(2, E | mW, SW(S, ZZ), '+ONE+') OP3(5, E | mW, SW(E, WW), '+GROW+')\n'),
       ('OP4(4, C | mZ | mW, SW(C, XX), SW(c1, ZZ), SW(c3, WW))','OP4(4, C | mZ | mW, SW(C, XX), SW(c1, ZZ), SW(c3, WW)) OP3(11, A | mW, SW(A, WW), SW(E, WW)) OP3(11, C | mZ | mW, SW(C, XYZW), SW(E, WW))'),
       ('OP3(0x42, C | 0xF0000, SW(uv, XYZW), 0xA0E40802) OP3(5, W | mX | mY, SW(uv, XYZW), SW(c2, XYZW)) OP3(0x42, W | 0xF0000, SW(W, XYZW), 0xA0E40803)',
        'OP2(1, C | mX | mY, SW(uv, XYZW)) OP2(1, C | mW, '+SIX+') OP3(0x5F, C | 0xF0000, SW(C, XYZW), 0xA0E40802) OP3(5, W | mX | mY, SW(uv, XYZW), SW(c2, XYZW)) OP2(1, W | mW, '+SIX+') OP3(0x5F, W | 0xF0000, SW(W, XYZW), 0xA0E40803)')]

def swap(s,pairs):
    for a,b in pairs:
        if s.count(a)!=1: raise ValueError('Unknown integration point: '+a[:50])
        s=s.replace(a,b)
    return s


def apply(g): (g/'walls.h').write_text(swap((g/'walls.h').read_text(),WALLS))

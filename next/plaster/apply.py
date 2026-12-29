"""Fallen plaster with brick behind it. Extends the wall program, needs the surfaces layer."""
from pathlib import Path
import shutil
HERE=Path(__file__).resolve().parent


def patch_walls(s):
    def edit(a,b):
        nonlocal s
        if s.count(a)!=1:raise ValueError('Unknown integration point: '+a[:60])
        s=s.replace(a,b)
    # Bits 3 and 4 of have name the plaster layer. The rest of the program sees the old value.
    a='wallSlots(mk[15], sl); int gt = WGRT > 0 && sl[2] >= 0;'
    edit(a,a+'\n    int pw = have >> 3, pc = -1, ps3[4], pn = 0; UINT pu = 0; have &= 7; if (pw && (T + 7 + PL_REGS > 31 || !plSource(a, n, &pc, &pu) || !plSamplers(pu, sl, ps3))) return 0; DWORD PK = T + 7;')
    a='    if (mk[0] & 12) OP2(1, A | mZ | mW, SW(uv, XYZW))\n'
    edit(a,a+'    if (pw) m = plMask(o, m, PK, in, us, pc, sun, ps3, pw == PL_STONE);\n')
    a='    static const float SK[3][4]'
    edit(a,'    if (pw) m = plDeclare(o, m, ps3);\n'+a)
    a='OP3(5, D | mX | mY | mZ, SW(D, XYZW), SW(W, XX)) } } i += 1 + l; }\n'
    edit(a,'''OP3(5, D | mX | mY | mZ, SW(D, XYZW), SW(W, XX)) } }
        if (pw && op == 0x42 && l == 3 && (a[i+3] & 0x70001800) == 0x20000800) { UINT s = a[i+3] & 0x7FF, sc = lay == 4 ? pw + 1 : 1, sn = lay == 4 ? pw - 1 : 0;
            if (pw != PL_STONE && (s == sc || s == sn)) { if ((a[i+1] & 0x701F1800) != 0x000F0000 || a[i+3] >> 16 != 0xA0E4) return 0; pn += s == sc ? 1 : 16; m = plReplace(o, m, a[i+1] & 0x7FF, PK, s == sn); }
            if (lay == 4 ? s == 2 || s == 3 : s == 1) { DWORD D = a[i+1] & 0x7FF; if ((a[i+1] >> 16 & 7) != 7 || a[i+1] & 0x70001800) return 0; OP3(5, D | mX | mY | mZ, SW(D, XYZW), SW(PK + 6, XYZW)) } }
        i += 1 + l; }
    if (pw && pw != PL_STONE && pn != 17) return 0;      /* one colour and one normal sample, nothing else */
''')
    a='static IDirect3DPixelShader9 *wallPS('
    edit(a,'#include "plaster.h"\n'+a)
    a='static int wall(Dev *d, const DWORD *key,'
    edit(a,'#include "plaster_d9.h"\n'+a)
    edit('wallOf(d, ps, have))','plWall(d, ps, have, key, lay, b, mi, nv, s, n, &pon))')
    a='    int k[4], any = 0;'
    edit(a,'    if (pl.mode && t == D3DPT_TRIANGLELIST) plNeighbour(d, key, b, mi, nv, s, n);\n'+a)
    edit('int have = (ta ? 1 : 0) | (tb ? 2 : 0);','int pon = 0, have = (ta ? 1 : 0) | (tb ? 2 : 0); PlOld pold; pold.n = 0;')
    a='    if (!h && !IDirect3DDevice9_SetPixelShader(d, q->sh)) {'
    edit(a,'    if (!h && pon) h = plBind(d, q, lay, key, &pold);\n'+a)
    edit('        drawn = 1;\n    }\n    h = IDirect3DDevice9_SetPixelShader(d, ps);',
         '        drawn = 1; if (pon) plDrawn(key, lay, n);\n    }\n    h = IDirect3DDevice9_SetPixelShader(d, ps);\n    if (pon) h |= plUnbind(d, &pold);')
    return s


def apply(g):
    if not (g/'stone_d9.h').exists():raise ValueError('The plaster layer needs the surfaces layer')
    for name in ('plaster.h','plaster_d9.h','plaster_holds.h','plaster_cards.h'):
        if (g/name).exists():raise ValueError('Already patched')
        shutil.copyfile(HERE/name,g/name)
    f=g/'walls.h'
    f.write_text(patch_walls(f.read_text()))
    f=g/'blades.c'; s=f.read_text()
    for a,b in (('wallInit(d);','wallInit(d); plInit();'),('\n    swRelease();','\n    plRelease(); swRelease();'),
                ('#include "tear.h"\n','#include "plaster_cards.h"      /* after the holds layer */\n#include "tear.h"\n')):
        if s.count(a)!=1:raise ValueError('Unknown integration point: '+a)
        s=s.replace(a,b)
    f.write_text(s)

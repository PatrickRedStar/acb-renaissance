"""Install the meadow layer into a disposable graphics source tree."""
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent

def apply(gfx):
    filename = gfx / 'blades.c'
    dest = gfx / 'dressing.h'
    if filename.is_symlink() or dest.exists() or dest.is_symlink():
        raise ValueError('Refusing to overwrite an existing patch or follow a source symlink')
    text = filename.read_text()
    def unique(anchor):
        if text.count(anchor) != 1:
            raise ValueError(f'Unsupported grass implementation near {anchor[:65]!r}')
    def edit(anchor, replacement):
        nonlocal text
        unique(anchor)
        text = text.replace(anchor, replacement, 1)
    if 'dressing.h' in text or 'ndBuild(' in text:
        raise ValueError('Patch already present')
    for key in ('static V buf[9000*3]', 'vs = L ? 3 : 5', 'if (!L && cap > 5000) cap = 5000;',
                'static const float CS[3] = { 4, 8, 16 }, R1[3] = { 9, 24, 55 }, R2[3] = { 17, 46, 95 }',
                'r2 = R2[L]*lod, r1 = R1[L]*lod', 'fr = (r2 - ds)/(r2 - r1)',
                'if (lod < .4f) lod = .4f;', 'q->p == id && q->l == L',
                't.p[2] = (o.p[2] + h*f*(1 - .12f*f))*262136.f;', 'q->p[2]*w - .015f;',
                'static const BYTE q[9] = { 0, 1, 2, 1, 3, 2, 2, 3, 4 };',
                'static DWORD head = 0x100000, need;', 'static float sinf_(float x)',
                'static int covered(const float *W', 'static void grow(Cell *c, Patch *p, int both, int slot)'):
        unique(key)
    edit('#include "blade.h"', '#include "blade.h"\n#include "dressing.h"')
    edit('HdKey = key; Log = log; wallInit(d);', '''HdKey = key; Log = log; wallInit(d);
#if ND_DRESS
    ndInit();
#endif
    ''')
    edit('    c->cnt = (short)m; c->at = 1;', '''#if ND_DRESS
    ndCount[c-Ce]=0; ndStamp[c-Ce]=0;
#endif
    c->cnt = (short)m; c->at = 1;''')
    ring = '    if (head % RING + m*vs > RING) head += RING - head % RING;'
    edit(ring, '''#if ND_DRESS
    if (ndEnabled && !L && !paving && (both || Bl.a)) {
        int added=ndBuild(buf,(int)(sizeof buf/sizeof *buf),m,c->x,c->y,p->W);
        ndCount[c-Ce]=(unsigned char)added;
        m+=added; /* c->cnt remains the number of unmodified grass strips. */
    }
#endif
''' + ring)
    ready='if (c->at < 2) continue; int m = (int)(c->cnt*fr);'
    edit(ready, ready + '''
#if ND_DRESS
            if (!L && ndCount[c-Ce])
                need+=ndCharge(&ndStamp[c-Ce],(DWORD)frameNo,ndCount[c-Ce]);
#endif
           ''')
    draw='IDirect3DDevice9_SetStreamSource(d, 0, ring, c->at % RING*sizeof(V), sizeof(V)); if (L) IDirect3DDevice9_DrawPrimitive(d, D3DPT_TRIANGLELIST, 0, m); else base(d, D3DPT_TRIANGLELIST, 0, 0, m*5, 0, m*3); blades += m;'
    edit(draw, '''#if ND_DRESS
            HRESULT ndStream =
#endif
            '''+draw+'''
#if ND_DRESS
            if (ndEnabled && !L && !ndStream && ndCount[c-Ce]) {
                int rows=ndCount[c-Ce], first=5*c->cnt;
                float fade=ndFade(ds,lod);
                if (fade<1 && ndFits(c->cnt,rows,c->at % RING,RING)) {
                    float cv[4]={0,0,-.415f*fade,0};
                    if (!IDirect3DDevice9_SetVertexShaderConstantF(d,240,cv,1)) {
                        static unsigned ndDraws;
                        HRESULT ndResult=base(d,D3DPT_TRIANGLELIST,first,0,rows*5,0,rows*3);
                        if (!ndResult && (++ndDraws==1 || ndDraws%7200==0))
                            Log("DRESS draw=%d frame=%d triangles=%d",ndDraws,frameNo,rows*3);
                        IDirect3DDevice9_SetVertexShaderConstantF(d,240,wv,1);
                    }
                }
            }
#endif''')
    # All contextual checks completed before either file is created.
    with dest.open('xb') as f:
        f.write((HERE / dest.name).read_bytes())
    filename.write_text(text)

if __name__ == '__main__':
    if len(sys.argv)!=2:
        raise SystemExit('usage: python3 -B apply.py GFXDIR')
    try:
        apply(Path(sys.argv[1]))
    except (ValueError, OSError) as exc:
        raise SystemExit(str(exc))

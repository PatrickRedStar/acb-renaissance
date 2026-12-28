"""Install the surface pass in a private copy of y6 sources only."""
from pathlib import Path
import hashlib, shutil
HERE=Path(__file__).resolve().parent
def edit(s,a,b):
    if s.count(a)!=1:raise ValueError('Unknown integration point: '+a[:50])
    return s.replace(a,b)
def apply(g):
    for name in ['stone_mesh.h','stone_moulding.h','stone_clay.h','stone_budget.h','stone_d9.h','stone_tilt.h','stone_vs.h','stone_stencil.h','stone_rim.h','stone_time.h','material_time.h','material_load.h']:
        if (g/name).exists():raise ValueError('Already patched')
        shutil.copyfile(HERE/name,g/name)
    f=g/'walls.h'
    s=f.read_text()
    anchor='static int wall(Dev *d, const DWORD *key,'
    s=edit(s,anchor,'#include "stone_d9.h"\n'+anchor)
    anchor='static void wallInit(Dev *d) {'
    s=edit(s,anchor,anchor+'\n    swInit(d);\n    ')
    anchor='!q->sh || frameNo - q->fr < 30) return 0;'
    s=edit(s,anchor,'''!q->sh) return 0;
    if (frameNo - q->fr < 30) {
        if(sw.mode && (lay==1 || lay==4) && (have&1) && t==D3DPT_TRIANGLELIST && n && n<=SW_MAXF) {
            int kind=swClass(key[0],key[i0]);
            if(kind>=0) swPace(kind,SW_WARM,0);
        }
        return 0;
    }''')
    anchor='    if (!h && !IDirect3DDevice9_SetPixelShader(d, q->sh)) { *r = base(d, t, b, mi, nv, s, n); drawn = 1; }'
    s=edit(s,anchor,'''    if (!h && !IDirect3DDevice9_SetPixelShader(d, q->sh)) {
        int k = sw.mode && lay ? swClass(key[0],key[i0]):-1, mesh=0;
        if (k>=0) {
            DWORD hps=psHash(ps);
            if((have&1) && t==D3DPT_TRIANGLELIST && n && n<=SW_MAXF && swPixel(lay,hps))
                mesh=swDraw(d,ta,b,mi,nv,s,n,key[i0],r);
            else {
                SwStat *z=sw.stats+k;
                sw.kind=k;
                z->candidate++; z->gate++;
                swDetail(0,hps,((unsigned)lay<<16)|(have&7));
                swReport(z);
            }
        }
        if (!mesh) *r = base(d, t, b, mi, nv, s, n);
        drawn = 1;
    }''')
    f.write_text(s)
    f=g/'blades.c'
    a='static void checkSwap(Dev *d) {\n    if (d->lpVtbl->DrawIndexedPrimitive == Draw) return;'
    s=edit(f.read_text(),a,a+'\n    swRelease();')
    start=s.index('static IDirect3DTexture9 *load(Dev *d, const char *q) {')
    end=s.index('\n}',start)+2
    if hashlib.sha256(s[start:end].encode()).hexdigest()!='0d0ba44fb9571f018d0f821e50be29c09b04a06426d9ab2c53d72f2f3ff611b7':
        raise ValueError('Unrecognized synchronous texture loader')
    f.write_text(s[:start]+'#include "material_load.h"'+s[end:])

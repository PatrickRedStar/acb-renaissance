"""Integrate the ground profile only in an isolated copy of the mod."""
from pathlib import Path
import shutil
ROOT=Path(__file__).resolve().parent
def apply(g):
    p=g/'blades.c'
    s=p.read_text()
    anchor='static HRESULT Draw0(Dev *d, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT s, UINT n) {'
    draw='    else { cur = ps; WIDE(ps) if (wd) IDirect3DDevice9_SetPixelShader(d, cur); r = base(d, t, b, mi, nv, s, n); if (wd) IDirect3DDevice9_SetPixelShader(d, ps); }'
    release='    if (d->lpVtbl->DrawIndexedPrimitive == Draw) return;'
    init='wallInit(d);'
    for old,new in ((anchor,'#include "paving_d9.h"\n'+anchor),
                    (release,release+'\n    rpRelease();'),
                    (init,init+' rpInit();'),
                    (draw,'''    else { cur=ps; WIDE(ps)
        if (!(wd && !st && !ab_ && (ce&7)==7 && rpDraw(d,wk_,ps,cur,t,b,mi,nv,s,n,&r))) {
            if(wd) IDirect3DDevice9_SetPixelShader(d,cur);
            r=base(d,t,b,mi,nv,s,n);
            if(wd) IDirect3DDevice9_SetPixelShader(d,ps);
        }
    }''')):
        if s.count(old)!=1:raise ValueError('Unexpected integration point '+old[:48])
        s=s.replace(old,new)
    for name in ('paving_shader.h','paving_d9.h','rp_observe.h'):
        if (g/name).exists():raise ValueError('Already patched')
        shutil.copyfile(ROOT/name,g/name)
    p.write_text(s)

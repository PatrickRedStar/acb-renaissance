"""Repairs of the old base found by the code review: one entry a finding, (file, old text, new text). No new looks."""
SWEPT='if (%(n)s == %(max)d) { for (int i = 0; i < %(n)s;) if (lone(%(t)s[i].ps)) { UNKEEP(%(t)s[i].ps); %(t)s[i] = %(t)s[--%(n)s]; } else i++; if (%(n)s == %(max)d) return%(r)s; }'
FIXES={
'cloth-nature-1':[
 ('cloth.h','static int cloth(Dev *d, INT b,','''/* One vertex that is no number, or metres off, would stay in our cloth for good: the game draws such a frame itself. Ezio's cloth is under 2 m */
static int clothSane(const BYTE *a, UINT st, UINT nv) { const float *o = (const float *)a; for (UINT i = 0; i < nv; i++) for (int j = 0; j < 3; j++) { float p = ((const float *)(a + i*st))[j], q = p - o[j]; if (!(p > -1e5f && p < 1e5f && q > -8 && q < 8)) return 0; } return 1; }
static int cloth(Dev *d, INT b,'''),
 ('cloth.h','        if (!c->ready) { WORD *x;','        if (!clothSane(a, s0, nv)) { IDirect3DVertexBuffer9_Unlock(v0); goto out; }\n        if (!c->ready) { WORD *x;')],
'cloth-nature-5':[
 ('cloth.h','static int cloth(Dev *d, INT b,','''/* Does this pass read stream 1 at all? The game leaves foreign buffers in it, and a copy made without the layout smears the cape in the passes that do */
static int clothTwo(IDirect3DVertexDeclaration9 *dc) { D3DVERTEXELEMENT9 e[MAXD3DDECLLENGTH + 1]; UINT ne = MAXD3DDECLLENGTH + 1; if (IDirect3DVertexDeclaration9_GetDeclaration(dc, e, &ne)) return 1; for (UINT i = 0; i < ne && e[i].Stream != 0xFF; i++) if (e[i].Stream == 1) return 1; return 0; }
static int cloth(Dev *d, INT b,'''),
 ('cloth.h','if (v1 && s1 && !(u = clothUv(','if (v1 && s1 && clothTwo(dc) && !(u = clothUv(')],
'cloth-nature-6':[      # its own time, not the frame's: that may be spent already, and the straws would never be built
 ('straws.h','{ for (int c = 0; c < STO && t->seen < (int)n; c++, t->seen++) {','{ T0 for (int c = 0; c < STO && t->seen < (int)n && (c < 8 || tsc() - t0_ < MS/2); c++, t->seen++) {'),
 ('straws.h','t->vis[j] = (BYTE)o; }\n        goto out; }','t->vis[j] = (BYTE)o; }\n        T1(ftC) goto out; }')],
'effects-1':[
 ('wet.h',('if (nwc == 64) return;','if (nwet == 64) return;'),(SWEPT%dict(n='nwc',max=64,t='Wc',r=''),SWEPT%dict(n='nwet',max=64,t='Wc',r=''))),
 ('wet.h','IDirect3DPixelShader9_AddRef(ps); Log("лужи: шейдер','KEEP(ps); Log("лужи: шейдер'),
 ('fire.h','if (nfpc == 128) return 0;',SWEPT%dict(n='nfpc',max=128,t='Fpc',r=' 0')),
 ('fire.h','IDirect3DPixelShader9_AddRef(ps); Fpc[nfpc].ps = ps;','KEEP(ps); Fpc[nfpc].ps = ps;')],
'effects-2':[('wet.h','aoDone < frameNo - 2 || frameNo - eagleFr < 3) return;','aoDone < frameNo - 2 || aoZf < frameNo - 2 || frameNo - eagleFr < 3) return;')],
'effects-4':[
 ('fire.h','    static float t; static DWORD ms;','    if (!ripe(frP[0]) | !ripe(frP[1]) | !ripe(frS) | !ripe(frV)) return 0;      /* | and not ||: all four start to wait now */\n    static float t; static DWORD ms;'),
 ('crownlit.h','if (i >= 0) sh = Cyv[i].sh; k->vs = vs;','if (i >= 0) sh = Cyv[i].sh; if (!ripe(sh)) sh = 0; k->vs = vs;')],
'effects-3':[('wet.h','if (fr == frameNo) return 0; fr = frameNo; Bdc *q = bushDecl(d); short *a; if (!q || q->p < 0 || IDirect3DVertexBuffer9_Lock(v, o, st, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) return 0;',
 'if (fr == frameNo) return 0; Bdc *q = bushDecl(d); short *a; if (!q || q->p < 0 || IDirect3DVertexBuffer9_Lock(v, o, st, (void **)&a, D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)) return 0; fr = frameNo;')],
'effects-5':[
 ('hairz.h','IDirect3DDevice9_SetRenderTarget(d, 1, z);','IDirect3DSurface9 *r1 = 0; IDirect3DDevice9_GetRenderTarget(d, 1, &r1); IDirect3DDevice9_SetRenderTarget(d, 1, z);'),
 ('hairz.h','IDirect3DDevice9_SetRenderTarget(d, 1, 0); IDirect3DDevice9_SetRenderTarget(d, 0, rt);','IDirect3DDevice9_SetRenderTarget(d, 0, rt); IDirect3DDevice9_SetRenderTarget(d, 1, r1); DROP(r1);')],
'cloth-nature-3':[
 ('blades.c','static void checkSwap(Dev *d) {\n','''/* A hot swap leaves this module behind: give its buffers back, or every swap eats addresses. Zeroed, because the same image may be attached again */
static void natRelease(void) {
    for (int i = 0; i < 8; i++) DROP(St[i].v);
    for (int i = 0; i < 256; i++) DROP(Bi[i].w);
    for (int i = 0; i < 24; i++) { DROP(Gs[i].b.v); if (Gs[i].b.ao) HeapFree(GetProcessHeap(), 0, Gs[i].b.ao); }
    for (int i = 0; i < 48; i++) { DROP(Po[i].v); DROP(Po[i].w); DROP(Po[i].i); }
    for (int i = 0; i < 64; i++) { DROP(Bs[i].v); DROP(Bs[i].ib); if (Bs[i].ao) HeapFree(GetProcessHeap(), 0, Bs[i].ao); }
    DROP(stix); stix = 0; memset(St, 0, sizeof St); memset(Bi, 0, sizeof Bi); memset(Gs, 0, sizeof Gs); memset(Po, 0, sizeof Po); memset(Bs, 0, sizeof Bs);
#ifndef NOCLOTH
    for (int k = 0; k < NCK; k++) { clothFree(&Ci[k]); if (Ci[k].c) HeapFree(GetProcessHeap(), 0, Ci[k].c); Ci[k].c = 0; }
#endif
}
static void checkSwap(Dev *d) {
'''),
 ('blades.c','    filmRelease();\n','    filmRelease(); natRelease();\n')],
'grass-rocks':[      # the game draws rocks before the ground, when no blade is drawn yet in that frame: they were never noted
 ('blades.c','static void coverNote(Dev *d,','static int bladesWas; static int inMain(Dev *d);      /* blades of the whole last frame */\nstatic void coverNote(Dev *d,'),
 ('blades.c','blades = made = 0;','bladesWas = blades; blades = made = 0;'),
 ('blades.c','nv > 20000 || !blades) return;','nv > 20000 || !bladesWas) return;'),
 # scenery has these two strides only: people and the shadow pass would push the rocks out of the table
 ('blades.c','if (!vb) return; IDirect3DVertexBuffer9_Release(vb); IDirect3DPixelShader9 *ps = 0;','if (!vb) return; IDirect3DVertexBuffer9_Release(vb); if ((st != 24 && st != 20) || !inMain(d)) return; IDirect3DPixelShader9 *ps = 0;'),
 # the sides of a rock are steeper than 60 degrees; walls stay out
 ('blades.c','nz*nz < .25f*(nx*nx','nz*nz < .1f*(nx*nx'),
 # an object read again after 14 m takes its old place, or twice the objects would fill the table twice as fast
 ('blades.c','int first = e->st == 0; float ox','int first = e->st == 0, held = e->at, had = e->n; float ox'),
 ('blades.c','e->n = ntc - e->at; if (e->n) regrow','e->n = ntc - e->at; if (e->n <= had) { memcpy(Tc + held, Tc + e->at, e->n*sizeof *Tc); ntc = e->at; e->at = held; } if (e->n) regrow')],
}


def apply(g,only=None):
    for name,edits in FIXES.items():
        if only and name not in only: continue
        for file,old,new in edits:
            f=g/file; s=f.read_text()
            pairs=list(zip(old,new)) if isinstance(old,tuple) else [(old,new)]      # two spellings: the bare base and the full stack
            hit=[(a,b) for a,b in pairs if s.count(a)==1]
            if len(hit)!=1: raise ValueError(name+': unknown code in '+file+': '+pairs[0][0][:60])
            f.write_text(s.replace(*hit[0]))

"""Every repair on the real code of the build copy, cut out and run on fake devices. Each case must fail without its repair."""
from pathlib import Path
import runpy,shutil,subprocess,sys,tempfile
HERE=Path(__file__).resolve().parent; ROOT=HERE.parents[1]; sys.path.insert(0,str(ROOT/'tools'))
from baseline import overlay
MEND=runpy.run_path(str(HERE/'apply.py'))


def cut(s,a,b,bare='return;'):
    """From a up to b, b left out. A piece of a void function can go into one with a result: bare says how it returns."""
    i=s.index(a); return s[i:s.index(b,i)].replace('return;',bare)+'\n'


HOLD=('blades.c','static struct { void *p; int n; } Hl[8192];','static struct { IDirect3DVertexShader9 *vs, *sh; } VC[64];')
RIPE=('blades.c','static struct { void *sh; int fr; } Rp[2048];','static IDirect3DVertexShader9 *wind(')
CASES={
'cloth-nature-1':('cloth.c',[('blades.c','static int vbFits(','\n'),('cloth.h','static float hrP[3];','#include "cape_ezio.h"'),('cloth.h','/* буфер игры лежит','#ifdef CLREC'),('cloth.h','        cl_target(c, a, s0); IDirect3DVertexBuffer9_Unlock(v0); DWORD t','\0')]),
'cloth-nature-5':('cloth.c',[('blades.c','static int vbFits(','\n'),('cloth.h','static float hrP[3];','#include "cape_ezio.h"'),('cloth.h','/* буфер игры лежит','#ifdef CLREC'),('cloth.h','        cl_target(c, a, s0); IDirect3DVertexBuffer9_Unlock(v0); DWORD t','\0')]),
'cloth-nature-6':('straws.c',[('straws.h','#define STO 40','static Stk *sticks('),'static void probe(Stk *t, const BYTE *a, const WORD *x, UINT mi, UINT n) {\n',('straws.h','    if (t->want < 0 && n <= STT && t->seen < (int)n)','    if (t->want) { float sum'),'out: return; }\n']),
'effects-1':('tables.c',[HOLD,('wet.h','typedef struct { IDirect3DPixelShader9 *ps; int pos; } Wsc;','\n'),'static int water(Dev *d, IDirect3DPixelShader9 *ps, int kind, UINT n) {\n',('wet.h','    Wsc *c = 0; for (int i = 0;','if (!c->pos) return;','return 0;'),'return c->pos; }\n',
    ('fire.h','static IDirect3DPixelShader9 *frP[2]','static int fireKey('),'static int flame(Dev *d, IDirect3DPixelShader9 *ps) {\n',('fire.h','int k = -1; for (int i = 0; i < nfpc;','\n'),'return k; }\n']),
'effects-2':('gate.c',['static int gate(void) {\n',('wet.h','    if (wtBad || wtOff ||',' IDirect3DPixelShader9 *ps = 0;','return 0;'),'return 1; }\n']),
'effects-4':('ripe.c',[RIPE,('fire.h','static IDirect3DPixelShader9 *frP[2]','static int fireKey('),'static int fire(Dev *d) { int k = 1;\n',('fire.h','    if (!frN) { frN','    static float t; static DWORD ms;'),'return k; }\n',
    HOLD,('crownlit.h','static struct { IDirect3DVertexShader9 *vs, *sh; } Cyv[8];','\n'),'static IDirect3DVertexShader9 *crownMake(Dev *d, IDirect3DVertexShader9 *vs);\n',('crownlit.h','typedef struct { IDirect3DVertexShader9 *vs; float v[8]','    float W[12], C[4], L[4];'),'return 1; }\n']),
'effects-3':('track.c',[('wet.h','typedef struct { void *v; UINT o, s; int x, y;','typedef struct { IDirect3DPixelShader9 *ps; int pos; } Wsc;')]),
'effects-5':('hair.c',[('hairz.h','static void hairZ(','\n}\n'),'}\n']),
'cloth-nature-3':('swap.c',[('blades.c','typedef struct { void *vb; UINT at, s, n; DWORD sum; int chk, cnt, no;','static IDirect3DIndexBuffer9 *buix'),('straws.h','#define STT 1536','static void nrm3('),('straws_g.h','typedef struct { Bsh b; float c[3]','\n'),('pots_game.h','typedef struct { void *a, *b, *ib;',' static int potOff;'),
    'typedef struct { int ready; } Cloth; enum { NCK = 3 };\n',('cloth.h','typedef struct { void *v; UINT o, st; IDirect3DVertexBuffer9 *b; } Cs1;','static IDirect3DVertexBuffer9 *clothUv('),('blades.c','/* A hot swap leaves this module behind','static void checkSwap(')]),
'grass-rocks':('rocks.c',[('blades.c','typedef struct { void *vb; UINT s, n; INT b; int nv;','static Patch Pt[NP];'),'static Patch Pt[NP]; static Cell Ce[NC]; static const float CS[3] = { 4, 8, 16 };\n',('blades.c','#define NCV 8192','static DWORD mix4('),'static void present(void) {\n',('blades.c','need = 0; ','\n'),'}\n']),
}
with tempfile.TemporaryDirectory(prefix='mend-') as name:
    base=Path(name)/'base'; shutil.copytree(ROOT/'upstream/gfx',base)
    for v in ('y8','y9'): overlay(base,ROOT/'upstream'/v)
    s=(base/'blades.c').read_text(); a='static void checkSwap(Dev *d) {\n    if (d->lpVtbl->DrawIndexedPrimitive == Draw) return;\n'; assert s.count(a)==1; (base/'blades.c').write_text(s.replace(a,a+'    filmRelease();\n'))      # what the pools layer adds
    for case,(source,parts) in CASES.items():
        for fixed in (0,1):
            g=Path(name)/(case+str(fixed)); shutil.copytree(base,g)
            if fixed: MEND['apply'](g,{case})
            text={f:(g/f).read_text()+'\0' for f in {p[0] for p in parts if isinstance(p,tuple)}}
            try: (g/'cut.h').write_text(''.join(p if isinstance(p,str) else cut(text[p[0]],*p[1:]) for p in parts))
            except ValueError:
                if fixed: raise
                continue      # the repair is a function of its own, there was none
            flags=['clang','-O1','-g','-std=gnu11','-w','-msse4.1','-fno-pie','-no-pie','-fsanitize=address,undefined','-fno-sanitize=alignment,float-cast-overflow,shift','-fno-sanitize-recover=all','-DCASE_'+case.replace('-','_'),'-I',g,'-I',HERE]
            subprocess.run(flags+[HERE/source,'-lm','-o',g/'t'],check=True)
            r=subprocess.run([g/'t'],env={'ASAN_OPTIONS':'detect_leaks=0'},stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
            if fixed and r.returncode: raise SystemExit(case+': '+r.stderr[:2000])
            if not fixed and not r.returncode: raise SystemExit(case+': passes without the repair, so it proves nothing')
            if not fixed: before=r.stderr.strip().splitlines()[0][:90]
        print('%s OK (before: %s)'%(case,before if case!='cloth-nature-3' else 'no release at all'))

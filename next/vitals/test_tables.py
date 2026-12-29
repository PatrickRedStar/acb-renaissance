"""Hair, ground and shader tables of blades.c: full of things long gone, they must take new ones. The untouched source must fail."""
from pathlib import Path
import contextlib,importlib.util,io,subprocess,sys,tempfile
HERE=Path(__file__).resolve().parent; ROOT=HERE.parents[1]
s=importlib.util.spec_from_file_location('vitals_apply',HERE/'apply.py'); apply=importlib.util.module_from_spec(s); s.loader.exec_module(apply)
def between(text,a,b):
    if text.count(a)!=1: raise ValueError('Unknown source: '+a[:50])
    i=text.index(a); return text[i:text.index(b,i)]
def cut(text):
    line=lambda a:between(text,a,'\n')+'\n'
    return ('#pragma clang diagnostic ignored "-Weverything"\nstatic int lone(void*);\n#define DROP(x) ((void)(x))\n#define UNKEEP(x) ((void)(x))\n#define RIPE 30\n'
        +between(text,'typedef struct { float p[3]; DWORD n, t, c, uv, ao; } V;','/* ---- что лежит на земле')
        +line('#define SWEEP(T, n, key)')+between(text,'static struct { void *sh; int fr; } Rp[2048];','static IDirect3DVertexShader9 *wind(')
        +between(text,'typedef struct { IDirect3DVertexBuffer9 *vb; UINT at, nv; DWORD sum; int kind, chk;','static int kindOf(')+between(text,'static DWORD sumOf(','#ifndef HAIRMAX')
        +between(text,'static int swayCheck(','static int worldOf('))
with tempfile.TemporaryDirectory() as t:
    t=Path(t); old=(ROOT/'upstream/gfx/blades.c').read_text()
    for name in ('old','new'):
        d=t/name; d.mkdir(); (d/'blades.c').write_text(old)
        if name=='new':
            for edits in (apply.HAIR,apply.GROUND,apply.SHADERS): apply.tables(d,edits)
        (d/'cut.h').write_text(cut((d/'blades.c').read_text()))
        subprocess.run(['clang','-std=gnu11','-O1','-g','-w','-fsanitize=address,undefined','-fno-sanitize-recover=all','-I'+str(d),str(HERE/'test_tables.c'),'-lm','-o',str(d/'t')],check=True)
        for part in ('hair','ground','retry','shaders'):
            q=subprocess.run([str(d/'t'),part],capture_output=True,text=True,env={'ASAN_OPTIONS':'detect_leaks=0'})
            if (q.returncode==0)!=(name=='new') or q.returncode not in (0,1): raise SystemExit(f'{name} {part}: {q.returncode} {q.stdout}{q.stderr[-1500:]}')
            print(name,part,q.stdout.strip() or 'ok')

"""prRank from props_d9.h over every shader the game created, against the constant names in the shaders themselves."""
import os,re,subprocess,sys
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from cls import *
src=open('next/props/props_d9.h').read(); i=src.index('static int prRank('); fn=src[i:src.index('/* Оба шейдера',i)]
O='/tmp/acb-lab/'
open(O+'rank.c','w').write('''#include <stdio.h>
#include <string.h>
#include <stdint.h>
typedef uint32_t DWORD,UINT; typedef uint8_t BYTE; typedef struct { DWORD d[8192]; UINT n; DWORD h; } IDirect3DPixelShader9;
static int frameNo; static DWORD psHash(IDirect3DPixelShader9 *p) { return p->h; }
static int IDirect3DPixelShader9_GetFunction(IDirect3DPixelShader9 *p, DWORD *a, UINT *z) { if (p->n*4 > *z) return -1; memcpy(a, p->d, p->n*4); return 0; }
'''+fn+'''int main(int c, char **v) { static IDirect3DPixelShader9 s; for (int i = 2; i < c; i++) { char p[600]; snprintf(p, 600, "%s%s", v[1], v[i]); FILE *f = fopen(p, "rb"); s.n = fread(s.d, 4, 8192, f); fclose(f); sscanf(v[i], "%8x", &s.h); frameNo += 1000; printf("%s %d\\n", v[i], prRank(&s)); } }''')
subprocess.run(['clang','-w','-O1',O+'rank.c','-o',O+'rank'],check=True)
F=sorted(os.path.basename(p) for p in glob.glob(G+'*.ps')); got={}
for k in range(0,len(F),500): got.update(l.split() for l in subprocess.run([O+'rank',G]+F[k:k+500],capture_output=True,text=True,check=True).stdout.splitlines())
want={'A':2,'B':1,'-':0}; bad=[]; cnt=collections.Counter()
for f,r in got.items():
    r=int(r); h=f[:8]; cnt[r]+=1; w=want.get(cl.get(h,'-')[0])
    if (min(r&3,2))!=w: bad.append((h,r,cl.get(h)))
print('ranks',dict(cnt),'mismatches',len(bad),bad[:8])

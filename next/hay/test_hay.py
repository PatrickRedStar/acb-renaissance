"""The real shellPS and sunCut on a made-up hay shader: with the strand map no soft shadow fits in, without it one does."""
from pathlib import Path
import runpy,shutil,subprocess,sys,tempfile
HERE=Path(__file__).resolve().parent; SRC=HERE.parents[1]/'upstream'
MAIN=r'''
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(v) do { if (!(v)) { fprintf(stderr, "line %d: %s\n", __LINE__, #v); exit(1); } } while (0)
typedef unsigned DWORD, UINT; typedef unsigned char BYTE; typedef int HRESULT, Dev, IDirect3DPixelShader9;
#include "sun_ps.h"
static DWORD raw[4600], made[5200]; static UINT words; static int made_;
#define IDirect3DPixelShader9_GetFunction(p, a, z) (memcpy(a, raw, *(z)), 0)
#define IDirect3DDevice9_CreatePixelShader(d, code, dst) (memcpy(made, code, sizeof made), *(dst) = &made_, 0)
#define Log(...) (void)0
#define KEEP(x) (void)(x)
#define SWEEP(T, n, key)
typedef struct { void *src, *sh; int R; float sc; } Pat; static Pat Sp[128]; static int nsp;
#include "cut.h"
static UINT len(const DWORD *c) { UINT n = 1; while (c[n] != 0xFFFF) { n += 1 + (c[n] >> 24 & 15); CHECK(n < 5000); } return n + 1; }
static int reads(const DWORD *c, int slot) { int k = 0; for (UINT i = 1; c[i] != 0xFFFF; i += 1 + (c[i] >> 24 & 15)) k += ((c[i] & 0xFFFF) == 0x42 || (c[i] & 0xFFFF) == 0x5F) && c[i+3] == (0xA0E40800u | slot); return k; }
int main(int argc, char **argv) {
    (void)argv; DWORD *o = raw, soft[16384]; UINT m = 0; int d = 0, game = 0;
    o[m++] = 0xFFFF0300; DWORD dcl[] = { 0x0200001F, 0x80000005, 0x90030000, 0x0200001F, 0x80010005, 0x90070001, 0x0200001F, 0x80000000, 0x90031000, 0x0200001F, 0x90000000, 0xA00F0801, 0x0200001F, 0x90000000, 0xA00F080F }; memcpy(o + m, dcl, sizeof dcl); m += sizeof dcl/4;
    OP3(0x42, 0 | 0xF0000, SW(0x10000000, XYZW), 0xA0E40801)      /* the picture of the hay, slot 1 */
    OP2(1, 2 | mX | mY | mZ, 0xA0E40000 | 82) OP4(4, 3 | mX | mY | mZ, SW(0x10000001, XYZW), SW(2, XYZW), 0xA0E40000 | 84)
    OP2(1, 5 | 0xF0000, SW(3, XYZW)) for (int i = 0; i < 4; i++) { OP3(0x5F, 4 | 0xF0000, SW(5, XYZW), 0xA0E4080F) OP3(5, 0 | mX | mY | mZ, SW(0, XYZW), SW(4, XX)) } OP2(1, 0x00000800 | 0xF0000, SW(0, XYZW)) o[m++] = 0xFFFF; words = m;
    CHECK(sunCut(raw, words, soft, 16384) && reads(soft, 15) != 4);      /* the game's shader takes the soft shadow */
    CHECK(shellPS(&d, &game, 1)); CHECK(reads(made, 13) == 1 && !sunCut(made, len(made), soft, 16384));      /* the strands take its slot */
    if (argc > 1) return 0;      /* the former code ends here */
    CHECK(shellPS(&d, &game, 257)); CHECK(reads(made, 13) == 0 && reads(made, 1) == 1 && reads(made, 15) == 4); UINT n = sunCut(made, len(made), soft, 16384); CHECK(n && reads(soft, 13) && reads(soft, 1) == 1);
    CHECK(shellPS(&d, &game, 1) && shellPS(&d, &game, 257) && nsp == 2);      /* one of each, both remembered */
    puts("hay OK: strands keep slot 13, whole hay gets the soft sun shadow"); return 0; }
'''
def cut(s,a,end='\n}'):
    i=s.index(a); return s[i:s.index(end,i)+len(end)]+'\n'
with tempfile.TemporaryDirectory(prefix='hay-') as name:
    g=Path(name); shutil.copyfile(SRC/'y8/blades.c',g/'blades.c'); shutil.copyfile(SRC/'gfx/sun_ps.h',g/'sun_ps.h')
    runpy.run_path(str(HERE/'apply.py'))['apply'](g)
    b=(g/'blades.c').read_text(); sun=(SRC/'gfx/sun.h').read_text(); line=lambda s,p:next(l for l in s.splitlines() if l.strip().startswith(p))+'\n'
    (g/'cut.h').write_text(''.join(line(sun,p) for p in ('#define SUN_T(','#define SUN_K('))+cut(sun,'static UINT sunCut(')+''.join(line(b,p) for p in ('#define SW(','enum { XYZW =','#define OP2(','#define OP3(','#define OP4('))+cut(b,'static IDirect3DPixelShader9 *shellPS('))
    (g/'t.c').write_text(MAIN)
    subprocess.run(['clang','-O1','-g','-std=gnu11','-w','-fsanitize=address,undefined','-fno-sanitize-recover=all','-I',g,g/'t.c','-o',g/'t'],check=True); subprocess.run([g/'t'],check=True)

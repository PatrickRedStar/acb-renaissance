"""Log the free address space and the place of a crash, refuse reads past the end of a game buffer, count puddles apart, and let full tables take new entries."""
from pathlib import Path
import re,shutil
HERE=Path(__file__).resolve().parent
PRES='static HRESULT WINAPI Pres(Dev *d, const RECT *a, const RECT *b, HWND h, const RGNDATA *g) {'
EDITS=(
 ('blades.c','#include <d3d9.h>\n','#include <d3d9.h>\n#include "vitals_lock.h"\n'),
 ('blades.c',PRES,'#include "vitals.h"\n'+PRES+' vtPulse();'),
 ('blades.c','log; wallInit(d);','log; vtInit(); wallInit(d);'),
 ('plug.sh','GetModuleFileNameA@12;','GetModuleFileNameA@12 VirtualQuery@12 AddVectoredExceptionHandler@8 GetModuleHandleA@4 GetCurrentThreadId@0;'),
)
# Tables of blades.c that filled up once and never gave a place back. Each takes the place of the entry unseen for longest.
HAIR=(
 ('if (nme == 64) return;','if (nme == 64) { int o = 0; for (int i = 1; i < 64; i++) if (Me[i].chk < Me[o].chk) o = i; if (frameNo - Me[o].chk <= 300) return;      /* a drawn mesh is checked every 90 frames */\n'
  '        Me[o] = Me[--nme]; for (int j = 0; j < 96; j++) Sw[j].m = Sw[j].m == o + 1 ? 0 : Sw[j].m == nme + 1 ? o + 1 : Sw[j].m; }\n   '),
)
GROUND=(
 ('% NP; int k = 0; for (; k < 64 && Pt[i].vb','% NP; int k = 0, o = (int)i, take = 0; for (; k < 64 && Pt[i].vb'),
 ('Pt[i].b == b); k++) i = (i + 1) % NP; if (k == 64) return 0;','Pt[i].b == b); k++) { if (Pt[i].chk < Pt[o].chk) o = (int)i; i = (i + 1) % NP; }\n'
  '    if (k == 64) { if (frameNo - Pt[o].chk <= 600) return 0; i = o; take = 1; }'),
 ('if (p->vb && p->sum == h)','if (!take && p->vb && p->sum == h)'),
 ('if (!p->v) { HeapFree(GetProcessHeap(), 0, v); return 0; }','if (!p->v) { HeapFree(GetProcessHeap(), 0, v); p->sum = ~h; return 0; }      /* the failed read is tried again */'),
 ('static Patch *patchOf(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n) {\n','''/* The copy of ground unseen for a minute goes, one place a frame. The key stays, or searches would stop at the hole. */
static void patchOld(void) {
    static int at, fr; if (fr == frameNo) return; fr = frameNo; at = (at + 1) % NP; Patch *p = &Pt[at]; if (!p->v || frameNo - p->chk <= 3600) return;
    HeapFree(GetProcessHeap(), 0, p->v); p->v = 0; p->sum = ~p->sum; for (int j = 0; j < NC; j++) if (Ce[j].p == at + 1) Ce[j].at = 0;
}
static Patch *patchOf(Dev *d, INT b, UINT mi, UINT nv, UINT s, UINT n) {
    patchOld();
'''),
)
SHADERS=(
 ('if (Rp[h].sh == sh) return frameNo - Rp[h].fr >= RIPE;','if (Rp[h].sh == sh) { if (Rp[h].fr < 0) { Rp[h].fr = frameNo; return RIPE <= 0; } return frameNo - Rp[h].fr >= RIPE; }'),
 ('Rp[h].fr = frameNo; return RIPE <= 0; } } return 1; }\n','Rp[h].fr = frameNo; return RIPE <= 0; } } return 1; }\n'
  '/* A released shader: the next one at this address is new and waits its half second. */\n'
  'static void unripe(void *sh) { UINT h = ((DWORD)sh >> 4)*2654435761u >> 21; for (int i = 0; sh && i < 16 && Rp[h].sh; i++, h = (h + 1) & 2047) if (Rp[h].sh == sh) { Rp[h].fr = -1; return; } }\n'),
 ('if (lone(T[i_].key)) { DROP(T[i_].sh);','if (lone(T[i_].key)) { unripe(T[i_].sh); DROP(T[i_].sh);'),
)
def tables(g,edits):
    f=g/'blades.c'; s=f.read_text()
    for a,b in edits:
        if s.count(a)!=1: raise ValueError('Unknown table: '+a[:60])
        s=s.replace(a,b)
    f.write_text(s)
def puddles(g):
    """blades.c counts its distance shaders in a static nwc too, and C makes one variable of both. Past 64 in all, the
    puddles wrote behind Wc[64] and put a 1 where wtPS[2] is: the game crashed when the next river came into view."""
    f=g/'wet.h'; s,n=re.subn(r'\bnwc\b','nwet',f.read_text())
    if n!=4: raise ValueError('Unknown puddle counter: %d'%n)
    f.write_text(s)
def apply(g):
    puddles(g)
    for edits in (HAIR,GROUND,SHADERS): tables(g,edits)
    for name,a,b in EDITS:
        f=g/name; s=f.read_text()
        if s.count(a)!=1: raise ValueError('Unknown integration point: '+a[:50])
        f.write_text(s.replace(a,b))
    shutil.copyfile(HERE/'lock.h',g/'vitals_lock.h'); shutil.copyfile(HERE/'vitals.h',g/'vitals.h')

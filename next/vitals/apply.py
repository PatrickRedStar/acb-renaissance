"""Log the free address space and the place of a crash, refuse reads past the end of a game buffer, and count puddles apart."""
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
def puddles(g):
    """blades.c counts its distance shaders in a static nwc too, and C makes one variable of both. Past 64 in all, the
    puddles wrote behind Wc[64] and put a 1 where wtPS[2] is: the game crashed when the next river came into view."""
    f=g/'wet.h'; s,n=re.subn(r'\bnwc\b','nwet',f.read_text())
    if n!=4: raise ValueError('Unknown puddle counter: %d'%n)
    f.write_text(s)
def apply(g):
    puddles(g)
    for name,a,b in EDITS:
        f=g/name; s=f.read_text()
        if s.count(a)!=1: raise ValueError('Unknown integration point: '+a[:50])
        f.write_text(s.replace(a,b))
    shutil.copyfile(HERE/'lock.h',g/'vitals_lock.h'); shutil.copyfile(HERE/'vitals.h',g/'vitals.h')

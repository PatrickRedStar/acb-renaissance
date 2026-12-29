"""Detailed models and small things from farther away: one operand in the game's code and two of its distances, ACB_LOD."""
from pathlib import Path
import shutil
HERE=Path(__file__).resolve().parent
PRES='static HRESULT WINAPI Pres(Dev *d, const RECT *a, const RECT *b, HWND h, const RGNDATA *g) {'
def apply(g):
    if (g/'lod.h').exists(): raise ValueError('Already patched')
    f=g/'blades.c'; s=f.read_text()
    for a,b in ((PRES,'#include "lod.h"\n'+PRES+' lodPulse();'),('wallInit(d);','lodInit(); wallInit(d);')):
        if s.count(a)!=1: raise ValueError('Unknown integration point: '+a[:50])
        s=s.replace(a,b)
    f.write_text(s)
    f=g/'plug.sh'; s=f.read_text()
    for name in ('VirtualQuery@12','GetModuleHandleA@4'):      # the vitals layer imports them too
        if name in s: continue
        if s.count('GetModuleFileNameA@12')!=1: raise ValueError('Check kernel32 imports')
        s=s.replace('GetModuleFileNameA@12','GetModuleFileNameA@12 '+name)
    if 'VirtualProtect@16' not in s: raise ValueError('Check kernel32 imports')
    f.write_text(s); shutil.copyfile(HERE/'lod.h',g/'lod.h')

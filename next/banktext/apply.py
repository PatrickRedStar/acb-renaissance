"""Narrow one overlapping label in the Russian bank menu, in a private copy of the sources."""
from pathlib import Path
import shutil
HERE=Path(__file__).resolve().parent
EDITS=(('static HRESULT WINAPI DrawP(Dev *d, D3DPRIMITIVETYPE t, UINT s, UINT n) {','#include "banktext.h"\nstatic HRESULT WINAPI DrawP(Dev *d, D3DPRIMITIVETYPE t, UINT s, UINT n) {'),
       ('    return baseDP(d, t, s, n); }\n','    return btDraw(d, t, s, n); }\n'))


def apply(g):
    if (g/'banktext.h').exists(): raise ValueError('Already patched')
    f=g/'light.h'; s=f.read_text()
    for a,b in EDITS:
        if s.count(a)!=1: raise ValueError('Unknown integration point: '+a[:50])
        s=s.replace(a,b)
    f.write_text(s); shutil.copyfile(HERE/'banktext.h',g/'banktext.h')

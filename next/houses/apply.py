"""Install window shutters and sills. Needs the surfaces layer applied first."""
from pathlib import Path
import shutil
HERE=Path(__file__).resolve().parent
def apply(g):
    if not (g/'stone_d9.h').exists():
        raise ValueError('The houses layer needs the surfaces layer')
    f=g/'blades.c'
    s=f.read_text()
    def edit(a,b):
        nonlocal s
        if s.count(a)!=1:raise ValueError('Unknown integration point: '+a[:50])
        s=s.replace(a,b)
    for name in ('window.h','window_d9.h'):
        if (g/name).exists():raise ValueError('Already patched')
    edit('#include "clutter.h"\n','#include "clutter.h"\n#include "window_d9.h"\n')
    edit('log; wallInit(d);','log; wallInit(d); hwInit(d);')
    edit('\n    swRelease();','\n    hwRelease();\n    swRelease();')
    a=': Draw0(d, t, b, mi, nv, s, n); if (vs)'
    edit(a,': Draw0(d, t, b, mi, nv, s, n); if (!r && !hs && !vs) hwDraw(d, b, mi, nv, s, n); if (vs)')
    f.write_text(s)
    for name in ('window.h','window_d9.h'):shutil.copyfile(HERE/name,g/name)

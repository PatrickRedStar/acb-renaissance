"""Install street props into a private copy of the sources. Needs the surfaces layer for its pass check."""
from pathlib import Path
import shutil
HERE=Path(__file__).resolve().parent
FILES=('props_keys.h','props_mesh.h','props_place.h','props_d9.h')
def apply(g):
    if not (g/'stone_d9.h').is_file(): raise ValueError('Props require the surfaces layer')
    f=g/'blades.c'
    s=f.read_text()
    for a,b in (
        ('#include "clutter.h"\n','#include "clutter.h"\n#include "props_d9.h"\n'),
        ('{ T0 coverNote(d, b, mi, nv, s, n); T1(ftC) }','{ T0 coverNote(d, b, mi, nv, s, n); prNote(d, b, mi, nv, s, n); T1(ftC) }'),
        ('HRESULT r = DrawX(d, t, b, mi, nv, s, n);','HRESULT r = DrawX(d, t, b, mi, nv, s, n); if (!r) prDraw(d, t);'),
        ('\n    swRelease();','\n    swRelease(); prRelease();'),
    ):
        if s.count(a)!=1: raise ValueError('Unknown integration point: '+a[:50])
        s=s.replace(a,b)
    for name in FILES:
        if (g/name).exists(): raise ValueError('Already patched')
        shutil.copyfile(HERE/name,g/name)
    f.write_text(s)

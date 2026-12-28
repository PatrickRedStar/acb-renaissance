"""Never draw a horse tail stretched across the street: take its last whole pose or leave it out for that frame.

Needs the layers that patch blades.c around tear.h applied first."""
from pathlib import Path
import shutil


def edit(path,pairs):
    s=path.read_text()
    for a,b,n in pairs:
        if s.count(a)!=n:
            raise ValueError('Unexpected cloth guard: '+a[:60])
        s=s.replace(a,b)
    path.write_text(s)


def apply(g):
    if (g/'tail.h').exists():
        raise ValueError('Already patched')
    # Buffers go round in threes, so a whole pose stays usable for two frames. A longer stretch is left out.
    edit(g/'tear.h',(
        ('    struct Trn *use;\n','    struct Trn *use;\n    int hide;      /* tail.h: no whole pose, leave it out */\n',1),
        ('static Trn trT[2][TRN];\nstatic int trCount[2],','static Trn trT[3][TRN];\nstatic int trCount[3],',1),
        ('trDrop(frameNo & 1);   /* после ++frameNo: освобождаем позапрошлый кадр */','trDrop(frameNo % 3);   /* после ++frameNo: освобождаем кадр трёхкадровой давности */',1),
        ('trDrop(0); trDrop(1);','trDrop(0); trDrop(1); trDrop(2);',1),
        ('int prev = (frameNo & 1) ^ 1,','int prev = (frameNo + 2) % 3,',1),
        ('int cur = frameNo & 1;','int cur = frameNo % 3;',1),
        ('static void trCheck(Trn *t) {','#include "tail.h"\nstatic void trCheck(Trn *t) {',1),
        ('t->use = 0;\n','t->use = 0; t->hide = 0;\n',1),
        ('    trCheck(t);\n','    if (tailBad(t) && tailIs(d)) tailFix(t); else trCheck(t);\n',1),
        ('return t->use ? t : 0;','return t->use || t->hide ? t : 0;',2)))
    edit(g/'blades.c',(
        ('    if (tr) {\n        HRESULT hr = IDirect3DDevice9_SetStreamSource(d, 0, tr->use->vb,',
         '    if (tr && tr->hide) { drawing = 0; return D3D_OK; }\n    if (tr) {\n        HRESULT hr = IDirect3DDevice9_SetStreamSource(d, 0, tr->use->vb,',1),))
    shutil.copyfile(Path(__file__).with_name('tail.h'),g/'tail.h')

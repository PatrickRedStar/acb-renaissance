"""Opt-in exposure compensation on a fresh copy. The shipping layer stays unchanged."""
from pathlib import Path
import hashlib
import shutil

HERE=Path(__file__).resolve().parent
EXPECTED={
    'waft.h':'e3a73f76ac1ccbb100b731430a2e42f2135e2b2a34bcee42de8df40f3b0a8015',
    'waft_math.h':'402e95c2f7213a6c3aa44d1820428931a95cd0c4dd5c63df5e8d0e63980c20af',
    'waft_code.h':'e018e4b276257a74e1019fee2fe2534e62abcb368a8e24fe9d7032a6879f1cf2'}


def once(s,anchor,new):
    if s.count(anchor)!=1:
        raise ValueError('Different light path')
    return s.replace(anchor,new)


def apply(gfx):
    gfx=Path(gfx).resolve(strict=True)
    if (gfx.is_relative_to(HERE.parents[1]) or (gfx/'wf_sweep.h').is_symlink() or
            (gfx/'wf_sweep.h').exists() or any((p/f).exists() for p in (gfx,*gfx.parents)
                    for f in ('ACBSP.exe','ACRSP.exe','.git'))):
        raise ValueError('Expected a new isolated build folder')
    for name,digest in EXPECTED.items():
        p=gfx/name
        if p.is_symlink() or p.stat().st_nlink!=1 or hashlib.sha256(p.read_bytes()).hexdigest()!=digest:
            raise ValueError('Unexpected particle input '+name)
    m=(gfx/'waft_math.h').read_text()
    m=once(m,'static int wfBuild(', 'static unsigned char sweepIds[wfQuads];\nstatic int wfBuild(')
    m=once(m,'        static const signed char tile',
           '        sweepIds[vertices/6]=(unsigned char)i;\n        static const signed char tile')
    h=(gfx/'waft.h').read_text()
    h=once(h,'#include "waft_code.h"','''#include "waft_code.h"
#include "wf_sweep.h"
static WfExposure wfExposure;''')
    h=once(h,'    int touched=0, fault=0;', '''    int touched=0, fault=0;
    wfSweepOpen(&wfExposure,wfLast,previous,dt);''')
    h=once(h,'        if (!count) continue;', '''        if (!count) continue;
        wfSweepQuads(&wfExposure,wfCount,rank+i,&view,vertices,count,sweepIds);''')
    shutil.copyfile(HERE/'wf_sweep.h',gfx/'wf_sweep.h')
    (gfx/'waft_math.h').write_text(m)
    (gfx/'waft.h').write_text(h)

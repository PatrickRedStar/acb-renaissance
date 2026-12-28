"""Guarded D3D9 comparison of two height fields and the released vertex path."""
import argparse
import hashlib
import itertools
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

HERE=Path(__file__).resolve().parent
ROOT=HERE.parent
sys.path.insert(0,str(HERE))
import lab_suite

FILES=('run.sh','launch.sh','3ca97557.vs','4d76bef0.vs','w_9f798707.tex','9f798707.tex','d8486d16.tex')
SOURCES=('trim_sweep.hlsl','trim_sweep.c','trim_metric.h','profile_grid.h','film_device.h')
RESULTS=('status.txt','sweep.jsonl','sample.bgra')


def sha(file):
    with file.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()


def require(ok,why):
    if not ok: raise ValueError(why)


def read(path):
    return json.loads(path.read_text())


def verify(lab):
    log=(lab/'status.txt').read_text().splitlines()
    rows=[json.loads(line) for line in (lab/'sweep.jsonl').read_text().splitlines()]
    require(len(log)==10 and log[-1]=='PASS' and len(rows)==144,'partial run')
    require((lab/'sample.bgra').stat().st_size==3*4*2*17*320*180*4,'missing frames')
    trials=itertools.product(range(3),range(3),range(4),range(2),range(2))
    for ix,(r,(g,b,p,c,v)) in enumerate(zip(rows,trials,strict=True)):
        require([r[k] for k in ('grid','band','path','color','fit')]==[g,b,p,c,v],'order')
        d=r['div']
        require(log[g*3+b]==f'{g} {b} {d}' and 8<=d<=48 and 1<=r['peak']<=255,'height')
        n=(76,4,200)[g]
        require(r['verts']==n*(d+1)*(d+2)//2 and r['faces']==n*d*d,'grid')
        require(0<r['nonzero']<=r['visible']<=320*180*65,'uncovered')
        for mode in ('material','shape'):
            t=r[mode]
            require(t['invalid']==0 and t['all']['n']==63*320*180,'mask')
            require(t['edge']['n']==t['isolated']+t['holes'] and t['covered']['n']==t['depth']['n'],
                    'coverage split')
            require(t['covered']['n']+t['edge']['n']<=t['all']['n'],'coverage overlap')
            for k in ('all','covered','depth','edge'):
                u=t[k]
                require(0<=u['ge16']<=u['ge8']<=u['ge4']<=u['n'] and 0<=u['peak']<=255,'thresholds')
            require(t['coincident8']<=min(t['covered']['ge8'],t['jumpWindows']),'coincidence')
        require(r['material']['depth']==r['shape']['depth'],'height diverged')
        if c:
            a=rows[ix-2]
            require({k:q for k,q in r.items() if k!='color'}==
                    {k:q for k,q in a.items() if k!='color'},'neutral VS mismatch')
        if v:
            require(r['digest']!=rows[ix-1]['digest'],'no treatment response')
    return rows


def exercise(source,trial,lab,part,candidate=None):
    require(os.getenv('ROME_TONE_GUARD')=='active' and lab_suite.idle(),'use tests/tone_checks.py')
    require(not lab.exists() and not lab.is_relative_to(ROOT) and not lab.is_relative_to(trial)
            and not lab.is_relative_to(source) and not any((p/f).exists() for p in lab.parents
            for f in ('.git','ACBSP.exe','ACRSP.exe')),'fresh private lab required')
    h=lab_suite.check(source,trial/'dist')
    base=read(ROOT/'docs/moulding-01.json')
    require(h==base['candidate']==sha(ROOT/'dist/gfx_roma01.dll'),'wrong build')
    src={k:HERE/k if k.endswith('.sh') else source/k if k.endswith('.vs')
         else source/'gfx_hd'/k if k.startswith('w_') else trial/'gfx_r01'/k for k in FILES}
    for k,target in zip(FILES[-3:],('height','colour','normal')):
        require(sha(src[k])==base[target],'wrong input')
    if candidate is not None:
        import trim_fit
        src[trim_fit.N]=trim_fit.validate(candidate,trial/'gfx_r01')
    lab.mkdir(mode=0o700)
    for k,f in src.items():
        shutil.copyfile(f,lab/k)
    inputs={k:sha(f) for k,f in src.items()}
    files={k:sha(HERE/k) for k in SOURCES}
    subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main',
                    HERE/'trim_sweep.hlsl','-o','trim.bin'],cwd=lab,check=True)
    subprocess.run(['i686-w64-mingw32-gcc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                    '-Wno-unused-function','-msse2','-mfpmath=sse','-ffp-contract=off','-static',
                    '-Wl,--no-insert-timestamp',HERE/'trim_sweep.c','-o','trim.exe','-ld3d9','-luser32'],
                   cwd=lab,check=True)
    inputs.update({k:sha(lab/k) for k in ('trim.bin','trim.exe')})
    subprocess.run(['bash','run.sh','trim.exe',part],cwd=lab,check=True)
    require(all(v==sha(lab/k) for k,v in inputs.items()) and all(v==sha(HERE/k) for k,v in files.items())
            and lab_suite.check(source,trial/'dist')==h,'inputs changed')
    rows=verify(lab)
    meta=dict(candidate=h,part=part,inputs=inputs,sources=files,results={k:sha(lab/k) for k in RESULTS})
    (lab/'verified.json').write_text(json.dumps(meta,indent=2)+'\n')
    print(part,len(rows),'runs',len(rows)*65,'frames',h[:12])


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    for name in ('source','bundle','lab'): cli.add_argument(name,type=Path)
    cli.add_argument('part',choices=['primary','other'])
    cli.add_argument('--candidate',type=Path)
    opt=cli.parse_args()
    exercise(opt.source.resolve(),opt.bundle.resolve(),opt.lab.resolve(),opt.part,opt.candidate)

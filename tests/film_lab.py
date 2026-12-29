"""Replay the private puddle inputs under the offline lab interlock."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess

HERE=Path(__file__).resolve().parent
ROOT=HERE.parent
MAPS=('aea32aa1.tex','f0b2b110.tex','2024434d.tex')
SOURCES=('run.sh','launch.sh','film_gpu.c','film_device.h','film_ground.hlsl')
PROGRAMS=('base.bin','glaze.bin','ground.bin')
SIZES={'main':512,'other':512,'high':1024}


def check(condition,label):
    if not condition:
        raise ValueError('Reflection lab verification failed: '+label)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def source(folder):
    module=folder/'dist/gfx_roma01.dll'
    digest=sha(module)
    manifest=json.loads((folder/'dist/manifest.json').read_text())
    check(digest==manifest['module_sha256'],'module')
    return digest,manifest


def inputs(folder,old,hd):
    new,manifest=source(folder)
    prev,control=source(old)
    check(new!=prev and manifest['base_sha256']==control['base_sha256'],'baseline')
    g=folder/'gfx'
    layer=ROOT/'next/pools'
    film=runpy.run_path(str(layer/'apply.py'))
    read=film['code']
    header=(g/'film_code.h').read_text()
    check(header==film['variant'](g),'variant')
    check(sha(g/'film_d9.h')==sha(layer/'film_d9.h'),'runtime')
    orig=read((old/'gfx/ao_sh.h').read_text(),'WetP')
    check(orig==read((g/'ao_sh.h').read_text(),'WetP'),'water baseline')
    check('filmSelect(' in (g/'wet.h').read_text() and 'filmSelect(' not in (old/'gfx/wet.h').read_text(),'selector')
    check((old/'gfx/pools.h').read_bytes()==(g/'pools.h').read_bytes(),'ripple coefficients')
    maps={k:sha(hd/k) for k in MAPS}
    check(all(value==manifest['additional'][k]==control['additional'][k] for k,value in maps.items()),'maps')
    return dict(control=prev,candidate=new,maps=maps),orig,read(header,'FilmP')


def run(folder,old,hd,lab,series):
    check(os.environ.get('ACB_FILM_GUARD')=='active','use tools/pack_guard.py film')
    lab=lab.resolve()
    check(not any(lab.is_relative_to(path.resolve()) for path in (ROOT,hd.parent,old,folder)),'private output')
    info,ref,current=inputs(folder,old,hd)
    lab.mkdir(mode=0o700)
    for k in SOURCES:
        shutil.copyfile(HERE/k,lab/k)
    for k in MAPS:
        shutil.copyfile(hd/k,lab/k)
    for k in ('film_code.h','film_d9.h'):
        shutil.copyfile(folder/'gfx'/k,lab/k)
    (lab/'base.bin').write_bytes(ref)
    (lab/'glaze.bin').write_bytes(current)
    subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main',
                    'film_ground.hlsl','-o','ground.bin'],cwd=lab,check=True)
    subprocess.run(['i686-w64-mingw32-gcc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                    '-msse2','-mfpmath=sse','-static','-Wl,--no-insert-timestamp',
                    '-DFILM_INTEGRATION',f'-DFILM_SIDE={SIZES[series]}','film_gpu.c',
                    '-o','film.exe','-ld3d9','-luser32'],cwd=lab,check=True)
    subprocess.run(['bash','run.sh','film.exe','main' if series=='main' else 'other',
                    'base.bin','glaze.bin'],cwd=lab,check=True)
    verify(lab)
    info.update(series=series,side=SIZES[series],inputs={k:sha(lab/k) for k in
                (*SOURCES,*PROGRAMS,'film_d9.h','film_code.h','film.exe')},
                frames={k:sha(lab/k) for k in results()})
    (lab/'verified.json').write_text(json.dumps(info,indent=2)+'\n')
    print(series,info['candidate'],'4 paths x 64 frames x 2 shaders')


def results():
    return ['film.log']+[f'{name}-{j}.raw' for name in ('view','mix') for j in range(4)]


def verify(lab):
    log=(lab/'film.log').read_text().splitlines()
    for j in range(4):
        check((lab/f'view-{j}.raw').stat().st_size==129*320*180*4,'frame count')
        check((lab/f'mix-{j}.raw').stat().st_size==34*320*180*4,'blend count')
        for _ in range(34):
            parts=log.pop(0).split()
            check(parts[0]=='blend' and len(parts)==4,'blend line')
            a,b,c=(int(p.split('=')[1]) for p in parts[1:])
            check(a+b==57600 and a>18000 and b>12000 and 0<=c<=2,'readback')
        check(log.pop(0)==f'scene={j} frames=64 programs=2','scene')
    costs=[[],[]]
    if log[0]=='unsupported':
        log.pop(0)
    else:
        for batch in range(18):
            for order in range(2):
                variant=order^(batch&1)
                item=log.pop(0).split()
                check(item[:3]==['time',str(batch),str(variant)] and 0<float(item[3])<100000,'time')
                if batch>=2:costs[variant].append(float(item[3]))
    check(log==['FILM draw=1 frame=31 input=1 faces=2','PASS'],'activated')
    return costs


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    for name in ('folder','old','hd','lab'):
        cli.add_argument(name,type=Path)
    cli.add_argument('series',choices=list(SIZES))
    run(**vars(cli.parse_args()))

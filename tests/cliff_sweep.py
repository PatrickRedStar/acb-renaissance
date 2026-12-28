"""Whole 4096x2048 cliff at fixed UV, with a different LOD phase and four lights."""
from pathlib import Path
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from cliff_lab import m,mm,mix,pack_lab,references,KEY,NORMAL,TOOLS

LIGHTS=dict(m.SUNS,oblique=(.17,-.87,.46))
FILES={'pack_gpu.c':'pack_gpu.c','motion_metric.h':'motion_metric.h','pack_lab.py':'pack_lab.py',
       'mix_motion.h':'cliff_sweep.h','run.sh':'run.sh','launch.sh':'launch.sh'}
N=7*512*512


def prepare(base,overlay,initial,dest,inventory,direction):
    # Compile an alternate callback without modifying the ordinary GPU lab.
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        folder=Path(tmp)
        for k,name in FILES.items():
            shutil.copyfile(HERE/name,folder/k)
        old=pack_lab.HERE
        try:
            pack_lab.HERE=folder
            pack_lab.prepare(base,overlay,dest,[KEY+':'+NORMAL],inventory,mix=True,direction=direction)
        finally:
            pack_lab.HERE=old
    shutil.copyfile(initial,dest/'gfx_hd/ff00fe01.tex')


def inputs(dest,rows,manifest,original,direction):
    data=m.verify_inputs(dest,rows,manifest)
    m.check(data['mix']=={k:m.sha(HERE/f) for k,f in FILES.items() if not k.endswith('.sh')}
            and m.sha(dest/'gfx_hd/ff00fe01.tex')==original and
            data['fixture_sha256']==m.sha(dest/'fixture.h') and
            data['layer_sha256']==m.sha(dest/'overlay_layer.h')==pack_lab.digest(pack_lab.layer()) and
            (dest/'fixture.h').read_text().startswith('#define SIDE 512\n'+pack_lab.lighting(direction)[0]),
            'Different whole-chart inputs')
    return data


def validate(tiles):
    m.check(len(tiles)==32,'Incomplete chart')
    for i,r in enumerate(tiles):
        m.check(set(r)=={'row','col','stats','bins'} and
                (mix.integer(r['row'],3),mix.integer(r['col'],7))==divmod(i,8),'Wrong tile order')
        stats,bins=r['stats'],r['bins']
        m.check(len(stats)==3 and len(bins)==8 and sum(mix.integer(n,N) for n in bins)==N,'Bad bin count')
        for k,(count,total,peak) in enumerate(stats):
            mix.integer(count,N)
            mix.integer(total,N*255)
            mix.integer(peak,255)
            m.check(count==sum(n for b,n in enumerate(bins) if b&(1<<k)) and
                    (count>0)==(peak>=8) and peak+max(count-1,0)*8<=total<=count*peak+(N-count)*min(7,peak),
                    'Bad tile counters')


def total(tiles):
    out={}
    for i,tag in enumerate(('base','initial','filtered')):
        count,power,peak=zip(*(r['stats'][i] for r in tiles))
        out[tag]=[sum(count),sum(power),max(peak)]
    bins=[sum(col) for col in zip(*(r['bins'] for r in tiles))]
    for b,name in ((1,'vs_base'),(2,'vs_initial')):
        delta=[r['stats'][2][0]-r['stats'][b-1][0] for r in tiles]
        out[name]=dict(added=sum(n for i,n in enumerate(bins) if i&4 and not i&b),
                       removed=sum(n for i,n in enumerate(bins) if i&b and not i&4),
                       worse=sum(x>0 for x in delta),better=sum(x<0 for x in delta),same=delta.count(0))
    return out


def main(argv):
    arg=argparse.ArgumentParser(description=__doc__)
    for name in ('layer','inventory','candidate','output'):
        arg.add_argument(name,type=Path)
    opt=arg.add_mutually_exclusive_group(required=True)
    opt.add_argument('--run',action='store_true')
    opt.add_argument('--verify',action='store_true')
    a=arg.parse_args(argv)
    m.check(not a.run or os.getenv('ACB_MATRIX_GUARD')=='active','Use tools/pack_guard.py matrix chart')
    root=a.output.resolve()
    roots=[HERE.parent,a.layer.resolve(),a.candidate.resolve(),a.inventory.resolve().parent]
    m.check(not a.output.is_symlink() and not any(root.is_relative_to(p) for p in roots)
            and not any((d/'.git').exists() or (d/'ACBSP.exe').exists() or (d/'ACRSP.exe').exists()
                        for d in (root,*root.parents)), 'Use a separate private folder')
    pack,manifest,batch,refs=references(a.layer.resolve())
    rows=[r for r in batch if r['diffuse']==KEY]
    maps=a.candidate/'gfx_r01'
    meta=a.candidate/'cliff-01.json'
    proof=m.read(meta)
    alt=mm.adjust(pack,maps,rows,manifest)
    m.check(m.sha(meta)==m.sha(HERE.parent/'docs/cliff-01.json') and
            proof['files']=={k+'.tex':alt[k+'.tex']['result'] for k in (KEY,NORMAL)}
            and alt[NORMAL+'.tex']==manifest[NORMAL+'.tex'] and m.sha(TOOLS/'cliff_lod.cpp')==proof['solver'],
            'Unexpected variant')
    report=dict(schema=1,lab_only=True,release_pairs_added=0,reference=m.sha(meta),chart=[4096,2048],
                inventory=m.sha(a.inventory),variants=['base','initial','filtered'],lights={},
                samples_per_tile=N,threshold=8,levels=[.375+.5*t for t in range(9)],
                fixture=m.sha(HERE/'cliff_sweep.h'))
    all_tiles=[]
    if a.run:
        root.mkdir(mode=0o700,parents=True,exist_ok=False)
    for name,direction in LIGHTS.items():
        dest=root/name
        m.check(not dest.is_symlink(),'Linked output')
        if a.run:
            prepare(refs['main']/'gfx_hd',maps,pack/'gfx_r01'/(KEY+'.tex'),dest,a.inventory,direction)
        initial=manifest[KEY+'.tex']['result']
        doc=inputs(dest,rows,alt,initial,direction)
        if a.run:
            m.wait_idle()
            with (dest/'run.log').open('xb') as log:
                rc=subprocess.run(['bash','run.sh','pack.exe'],cwd=dest,stdout=log,stderr=subprocess.STDOUT).returncode
            if rc:
                sys.exit(rc)
            m.check(doc==inputs(dest,rows,alt,initial,direction),'Changed during run')
        checked=m.measurements(dest,rows,doc)
        if name in refs:
            ppm='pair-'+KEY+'.ppm'
            m.check(m.sha(dest/ppm)==m.sha(refs[name]/ppm),'Different near control')
        tiles=mix.read(dest,'tiles.jsonl')
        validate(tiles)
        report['lights'][name]=dict(direction=list(direction),program=doc['exe_sha256'],
              probes=checked['probes'],raw=m.sha(dest/'tiles.jsonl'),summary=total(tiles),
              count_grid=[[s[0] for s in r['stats']] for r in tiles])
        all_tiles.extend(tiles)
        print(name,total(tiles),flush=True)
    report['combined']=total(all_tiles)
    print('combined',report['combined'])
    target=root/'cliff-sweep-01.json'
    if a.run:
        with target.open('x') as out:
            json.dump(report,out,indent=2,allow_nan=False)
            out.write('\n')
    else:
        m.check(not target.is_symlink() and m.read(target)==report,'Changed chart proof')


if __name__=='__main__':
    main(sys.argv[1:])

"""Build a lab-only alternate mip chain for the folded metal strip."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import numpy as np

HERE=Path(__file__).resolve().parent
TOOLS=HERE.parent/'tools'
sys.path[:0]=[str(HERE),str(TOOLS)]
import check_material_pack as qc
from atlas_mix import m,mm,references
from metal_lab import PAIR

D,N=[k+'.tex' for k in PAIR]


def measure(path):
    out=[]
    with path.open('rb') as f:
        tag,levels=qc.layout(f.read(20))
        m.check(tag=='DXT1' and len(levels)==10 and levels[0][:2]==(512,128),'Wrong metal strip')
        for level,(w,h,size) in enumerate(levels[:5]):
            p=qc.decode(f.read(size),w,h,1)
            m.check((p[:,:,3]==255).all(),'Normal alpha is no longer constant')
            width=w//16
            rows=p[h//4:3*h//4,:,0].astype(float)
            fold=rows.reshape(-1,16,width).mean(axis=0)
            profile=fold.mean(axis=0)
            out.append(dict(mip=level,mean=round(float(profile.mean()),5),
                            span=round(float(np.ptp(profile)),5),
                            min_phase=int(profile.argmin()),max_phase=int(profile.argmax()),
                            consistent=int(((fold.argmin(axis=1)==profile.argmin())&
                                            (fold.argmax(axis=1)==profile.argmax())).sum())))
    return out


def source(layer):
    pack,manifest,_,refs=references(layer)
    base=refs['main']/'gfx_hd'
    rows=[r for batch in m.batches(pack) for r in batch if r['diffuse']==PAIR[0]]
    m.check(len(rows)==1 and rows[0]['normal']==PAIR[1],'Different material assignment')
    for f in (D,N):
        m.check(m.sha(base/f)==manifest[f]['source'] and
                m.sha(pack/'gfx_r01'/f)==manifest[f]['result'],'Different first reconstruction')
    return pack,base,rows,manifest


def build(pack,base,inventory,root):
    root.mkdir(mode=0o700,parents=True,exist_ok=False)
    maps=root/'gfx_r01'
    maps.mkdir()
    with tempfile.TemporaryDirectory(dir=root) as tmp:
        other=Path(tmp)/'copy'
        other.mkdir()
        counts=None
        for compiler,folder,flags in [('g++',maps,['-O2']),('clang++',other,
                ['-O1','-fsanitize=address,undefined','-fno-sanitize-recover=all'])]:
            exe=Path(tmp)/'filter'
            subprocess.run([compiler,'-std=c++17','-Wall','-Wextra','-Werror','-ffp-contract=off',
                            *flags,TOOLS/'zinc_lod.cpp','-o',exe],check=True)
            out=json.loads(subprocess.check_output([exe,pack/'gfx_r01',folder],timeout=45))
            m.check(counts is None or counts==out,'Different block count')
            counts=out
        for name in (D,N):
            m.check(m.sha(maps/name)==m.sha(other/name),'Different compressed data after sanitizer build')
    summary=qc.check(base,maps,root/'qc.json',inventory)
    m.check(summary['statuses']=={'pass':2},'Check compressed pair')
    with (root/'passes.json').open('x') as out:
        json.dump(dict(counts=counts,solver=m.sha(TOOLS/'zinc_lod.cpp'),inventory=m.sha(inventory),
                       files={p.name:m.sha(p) for p in maps.iterdir()},qc=m.sha(root/'qc.json')),out)


def validate(pack,base,rows,manifest,root,inventory):
    maps=root/'gfx_r01'
    proof=m.read(root/'passes.json')
    report=m.read(root/'qc.json')
    m.check(proof['solver']==m.sha(TOOLS/'zinc_lod.cpp') and proof['qc']==m.sha(root/'qc.json') and
            report['complete'] and report['summary']['statuses']=={'pass':2} and
            proof['files']=={p.name:m.sha(p) for p in maps.iterdir()} and
            set(proof['files'])=={D,N} and proof['inventory']==m.sha(inventory),'Different filter')
    alt=mm.adjust(pack,maps,rows,manifest)
    m.check(alt[D]==manifest[D],'Changed colour')
    normal=next(r for r in report['files'] if r['file']==N)
    changes=[r for r in normal['levels'] if r['bytes_changed']]
    m.check(changes and changes[0]['mip']==0 and len(changes)>1 and changes[-1]['mip']<=3,
            'No additional work or changed tail')
    a=measure(pack/'gfx_r01'/N)
    b=measure(maps/N)
    m.check(a[0]==b[0] and a[4]==b[4] and
            all(x['min_phase']==y['min_phase'] and x['max_phase']==y['max_phase']
                for x,y in zip(a[:3],b[:3])),'Moved fold')
    return alt,dict(schema=1,lab_only=True,release_pairs_added=0,solver=proof['solver'],levels=proof['counts'],
            files=proof['files'],inventory=proof['inventory'],qc=proof['qc'],
            profiles=dict(initial=a,filtered=b),normal_texels=normal['changed_pixels'],
            colour_unchanged_vs_initial=True,top_unchanged_vs_initial=True,
            additional_texels=sum(r['changed_pixels'] for r in changes[1:]),normal_levels=changes)


def main():
    arg=argparse.ArgumentParser(description=__doc__)
    for name in ('layer','inventory','output'):
        arg.add_argument(name,type=Path)
    opt=arg.add_mutually_exclusive_group(required=True)
    opt.add_argument('--build',action='store_true')
    opt.add_argument('--verify',action='store_true')
    a=arg.parse_args()
    root=a.output.resolve()
    roots=[HERE.parent,a.layer.resolve(),a.inventory.resolve().parent]
    m.check(not a.output.is_symlink() and not any(root.is_relative_to(p) for p in roots)
            and not any((d/'.git').exists() or (d/'ACBSP.exe').exists() or (d/'ACRSP.exe').exists()
                        for d in (root,*root.parents)), 'Use a separate private folder')
    pack,base,rows,manifest=source(a.layer.resolve())
    if a.build:
        build(pack,base,a.inventory,root)
    _,proof=validate(pack,base,rows,manifest,root,a.inventory)
    target=root/'zinc-fit-01.json'
    if a.build:
        with target.open('x') as out:
            json.dump(proof,out,indent=2,allow_nan=False)
            out.write('\n')
    else:
        m.check(not target.is_symlink() and m.read(target)==proof,'Changed fit')
    print(proof['levels'],proof['additional_texels'])


if __name__=='__main__':
    main()

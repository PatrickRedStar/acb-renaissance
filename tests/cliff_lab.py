"""Recheck the authored cliff after a BC-level stability pass on intermediate mips."""
from pathlib import Path
import argparse
import json
import os
import subprocess
import sys
import tempfile

HERE=Path(__file__).resolve().parent
TOOLS=HERE.parent/'tools'
sys.path[:0]=[str(HERE),str(TOOLS)]
from atlas_mix import m, mm, mix, pack_lab, references, CONTROL
import check_material_pack

KEY='cd433d35'
NORMAL='8f3acbf7'


def generate(src,layer,root,inventory):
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
                            *flags,TOOLS/'cliff_lod.cpp','-o',exe],check=True)
            out=json.loads(subprocess.check_output([exe,src,layer,folder],timeout=150))
            m.check(counts is None or counts==out,'Different block count')
            counts=out
        for key in (KEY,NORMAL):
            name=key+'.tex'
            m.check(m.sha(maps/name)==m.sha(other/name),'Different compressed data after sanitizer build')
    summary=check_material_pack.check(src,maps,root/'qc.json',inventory)
    m.check(summary['statuses']=={'pass':2},'Check compressed pair')
    with (root/'passes.json').open('x') as out:
        json.dump(dict(counts=counts,solver=m.sha(TOOLS/'cliff_lod.cpp'),
                       files={p.name:m.sha(p) for p in maps.iterdir()},qc=m.sha(root/'qc.json')),out)


def isolate(old,new):
    m.check(len(old)==len(new)==9,'Missing samples')
    for a,b in zip(old,new):
        m.check((a['view'],a['path'])==(b['view'],b['path']),'Wrong order')
        m.check(a['stats'][0::2]==b['stats'][0::2],'Changed original or normal readback')
        if a['path']=='near':
            m.check(a==b,'Top colour changed')
        # Preserve joint counts for original and normal-only events.
        for pair in (0,1,4,5):
            def count(row):
                return sum(n for k,n in enumerate(row['bins']) if k&5==pair)
            m.check(count(a)==count(b),'Changed control intersection')


def main(argv):
    arg=argparse.ArgumentParser(description=__doc__)
    for name in ('layer','inventory','mix','output'):
        arg.add_argument(name,type=Path)
    opt=arg.add_mutually_exclusive_group(required=True)
    opt.add_argument('--run',action='store_true')
    opt.add_argument('--verify',action='store_true')
    a=arg.parse_args(argv)
    m.check(not a.run or os.getenv('ACB_MATRIX_GUARD')=='active','Use tools/pack_guard.py matrix cliff')
    root=a.output.resolve()
    roots=[HERE.parent,a.layer.resolve(),a.mix.resolve(),a.inventory.resolve().parent]
    m.check(not a.output.is_symlink() and not any(root.is_relative_to(p) for p in roots)
            and not any((d/'.git').exists() or (d/'ACBSP.exe').exists() or (d/'ACRSP.exe').exists()
                        for d in (root,*root.parents)), 'Use a separate private folder')
    pack,manifest,batch,refs=references(a.layer.resolve())
    rows=[r for r in batch if r['diffuse']==KEY]
    source=refs['main']/'gfx_hd'
    archive=m.read(a.mix/'atlas-mix.json')
    m.check(archive['reference']==CONTROL and archive['inventory']==m.sha(a.inventory) and
            m.sha(a.mix/'atlas-mix.json')==m.sha(HERE.parent/'docs/atlas-mix-01.json'),'Unknown control')
    if a.run:
        root.mkdir(mode=0o700,parents=True,exist_ok=False)
        generate(source,pack/'gfx_r01',root,a.inventory)
    maps=root/'gfx_r01'
    proof=m.read(root/'passes.json')
    qc=m.read(root/'qc.json')
    m.check(proof['solver']==m.sha(TOOLS/'cliff_lod.cpp') and proof['qc']==m.sha(root/'qc.json') and
            qc['complete'] and qc['summary']['statuses']=={'pass':2} and
            proof['files']=={p.name:m.sha(p) for p in maps.iterdir()} and
            set(proof['files'])=={k+'.tex' for k in (KEY,NORMAL)},'Different filter')
    alt=mm.adjust(pack,maps,rows,manifest)
    m.check(alt[NORMAL+'.tex']==manifest[NORMAL+'.tex'],'Changed normal')
    report=dict(schema=1,lab_only=True,release_pairs_added=0,material=KEY,
                reference=m.sha(a.mix/'atlas-mix.json'),solver=proof['solver'],levels=proof['counts'],
                files=proof['files'],changed_texels=qc['summary']['changed_pixels'],
                normal_identical=True,mip_zero_identical=True,summary={},lights={})
    out=[]
    for light,ref in refs.items():
        prev=a.mix/light
        control=archive['lights'][light]
        m.check(m.sha(prev/'mix.jsonl')==control['proof']['motion'],'Different mixed controls')
        prior=[r for r in mix.read(prev,'mix.jsonl') if r['diffuse']==KEY]
        lab=root/light
        if a.run:
            pack_lab.prepare(source,maps,lab,[KEY+':'+NORMAL],a.inventory,mix=True,direction=m.SUNS[light])
        fixture=''.join(s for s in (prev/'fixture.h').read_text().splitlines(True)
                        if not s.startswith('    {0x') or s.startswith('    {0x'+KEY+'u,'))
        m.check(m.sha(prev/'fixture.h')==control['proof']['fixture'] and fixture==(lab/'fixture.h').read_text(),
                'Different lighting or sampling')
        before=mm.check_inputs(lab,rows,alt)
        if a.run:
            m.wait_idle()
            with (lab/'run.log').open('xb') as log:
                rc=subprocess.run(['bash','run.sh','pack.exe'],cwd=lab,stdout=log,stderr=subprocess.STDOUT).returncode
            if rc:
                sys.exit(rc)
            m.check(before==mm.check_inputs(lab,rows,alt),'Changed fixture')
        stats,records=mm.verify(lab,rows,{(KEY,NORMAL):ref},alt,True)
        ppm='pair-'+KEY+'.ppm'
        m.check(m.sha(lab/ppm)==m.sha(ref/ppm),'Top preview changed')
        isolate(prior,records)
        report['lights'][light]=dict(proof=stats,program=before['exe_sha256'])
        for orig,new in zip(prior,records):
            out.append(dict(light=light,view=orig['view'],path=orig['path'],base=orig['stats'][0],
                initial=orig['stats'][3],filtered=new['stats'][3],color=new['stats'][1],
                added=sum(new['bins'][8::2]),removed=sum(new['bins'][1:8:2])))
    report['sweeps']=out
    for part in ('near','mid','mip','all'):
        group=[r for r in out if part=='all' or r['path']==part]
        tally={}
        for name in ('base','initial','filtered'):
            count,energy,peak=zip(*(r[name] for r in group))
            tally[name]=[sum(count),sum(energy),max(peak)]
        report['summary'][part]=tally
        print(part,tally)
    target=root/'cliff-01.json'
    if a.run:
        with target.open('x') as f:
            json.dump(report,f,indent=2,allow_nan=False)
            f.write('\n')
    else:
        m.check(not target.is_symlink() and m.read(target)==report,'Different cliff report')


if __name__=='__main__':
    main(sys.argv[1:])

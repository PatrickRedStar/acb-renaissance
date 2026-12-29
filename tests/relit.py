"""Two pairs of isolated DXT textures tested in a verified moving light fixture."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import numpy as np

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from road_lab import require,sha,ROOT,read,FRAME,png,private,lab_suite
from waft_gpu import once
sys.path.insert(0,str(ROOT/'tools'))
import check_material_pack as qc

BASE=ROOT/'docs/ember-01.json'
PAGE=ROOT/'tools/relit_view.html'
SOLVER=ROOT/'tools/relit_lod.cpp'
MAPS=['37b3f468.tex','53d5ce92.tex','0ee03349.tex','09b78fe1.tex']
NICK=('stone.tex','wood.tex','block.tex','board.tex')
CODES=['tests/relit.c','tools/relit_lod.cpp','tests/ember_wall.hlsl','tests/ember.c',
       'tools/check_material_pack.py']+['tools/reliefpack/'+n for n in
       ('bc.hpp','worker.cpp','contour.hpp','signal.hpp')]
BUILD=['test.c','ember.c','relit.c','colour.ps','normal.ps','light.ps','relit.exe']
OUTPUTS=['relit.jsonl','relit.bgra','relit-test.txt','qc.json']


def reference(bundle,base,control):
    s=read(BASE)
    require(all(sha(ROOT/k)==v for k,v in s['sources'].items()),'different control source')
    spec=read(bundle/'pack.json')
    require(all(spec['files'][k]['result']==v==sha(bundle/'gfx_r01'/k)
                for k,v in s['maps'].items()),'unexpected starting maps')
    files={k:v for k,v in s['binary'].items() if k not in ('ember.exe','ember.c')}
    require(all(sha(control/k)==v for k,v in files.items()),'different control renderer')
    origin={k:spec['files'][k]['source'] for k in MAPS}
    require(all(sha(base/k)==v for k,v in origin.items()),'original map mismatch')
    return dict(control=sha(BASE),sources={k:sha(ROOT/k) for k in CODES},origin=origin,
                maps=s['maps'],files=files)


def check_mips(folder,prior,counts):
    for k in MAPS:
        a=(prior/k).read_bytes()
        b=(folder/k).read_bytes()
        step=8 if k=='09b78fe1.tex' else 16
        require(len(a)==len(b)==(2796236 if step==8 else 5592452) and a[:20]==b[:20] and len(counts[k])==3,'wrong layout')
        start=20
        for level in range(12):
            side=max(4,2048>>level)
            end=start+side*side*step//16
            if level in (1,2,3):
                n=side//4
                x=np.frombuffer(a[start:end],dtype=np.uint8).reshape(n,n,step)
                y=np.frombuffer(b[start:end],dtype=np.uint8).reshape(n,n,step)
                changed=np.any(x!=y,axis=2)
                record=counts[k][level-1]
                require(record['mip']==level and not changed[[0,-1],:].any() and
                        not changed[:,[0,-1]].any() and
                        0<changed.sum()==record['accepted']<=record['eligible'],
                        'changed edge or inconsistent accepted count')
            else:
                require(a[start:end]==b[start:end],'changes outside selected mip levels')
            start=end
        require(start==len(a),'unconsumed bytes')


def fit(opt):
    base,lab,prior=opt.base,opt.lab,opt.bundle/'gfx_r01'
    maps=lab/'gfx_r01'
    maps.mkdir()
    with tempfile.TemporaryDirectory(dir=lab) as temp:
        copy=Path(temp)/'recheck'
        copy.mkdir()
        counts=None
        for compiler,dest,flags in [('g++',maps,['-O2']),('clang++',copy,
                  ['-O1','-fsanitize=address,undefined','-fno-sanitize-recover=all'])]:
            exe=Path(temp)/'compress'
            subprocess.run([compiler,'-std=c++17','-Wall','-Wextra','-Werror',
                            '-ffp-contract=off',*flags,SOLVER,'-o',exe],check=True)
            data=json.loads(subprocess.check_output([exe,base,prior,dest],timeout=60))
            require(counts is None or counts==data,'different acceptance')
            counts=data
        require(all(sha(maps/k)==sha(copy/k) for k in MAPS),'different output')
    check_mips(maps,prior,counts)
    require(qc.check(base,maps,lab/'qc.json',opt.inventory)['statuses']=={'pass':4},'material checks')
    print(counts,flush=True)
    return counts


def build(opt):
    lab=opt.lab
    require(not os.path.lexists(lab),'new private lab required')
    spec=reference(opt.bundle,opt.base,opt.control)
    lab.mkdir(mode=0o700)
    counts=fit(opt)
    for k in spec['files']:
        shutil.copyfile(opt.control/k,lab/k)
    for k in spec['maps']:
        shutil.copyfile(opt.bundle/'gfx_r01'/k,lab/k)
    for original,k in zip(MAPS,NICK):
        shutil.copyfile(lab/'gfx_r01'/original,lab/k)
    source=(lab/'test.c').read_text()
    source=once(source,'#include "ember.c"','#include "relit.c"')
    source=once(source,'    runEmber();','    runRelit();')
    (lab/'test.c').write_text(once(source,'ember-test.txt','relit-test.txt'))
    wall=(HERE/'ember.c').read_text()
    wall=once(wall,'static int corner,centreY;','static int corner,centreY;\nstatic float offsetY;')
    (lab/'ember.c').write_text(once(wall,'cmE[0],centreY*units,','cmE[0],centreY*units+offsetY,'))
    shutil.copyfile(HERE/'relit.c',lab/'relit.c')
    for mode in ('colour','normal','light'):
        code=(HERE/'ember_wall.hlsl').read_text()
        if mode!='colour':
            code=once(code,'tex2Dlod(albedo,uv).rgb','float3(.45,.38,.32)')
        if mode!='normal':
            code=once(code,'lerp(code.rg,code.ag,mode.x)*2.-1.','float2(0.,0.)')
        subprocess.run(['vkd3d-compiler','-x','hlsl','-p','ps_3_0','-b','d3dbc',
                        '-e','main','-o',lab/(mode+'.ps'),'-'],input=code.encode(),check=True)
    subprocess.run(['i686-w64-mingw32-gcc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                    '-Wno-unused-function','-msse2','-mfpmath=sse','-ffp-contract=off',
                    '-static','-Wl,--no-insert-timestamp','test.c','-o','relit.exe',
                    '-ld3d9','-luser32'],cwd=lab,check=True)
    binary={n:sha(lab/n) for n in BUILD}
    candidate={k:sha(lab/'gfx_r01'/k) for k in MAPS}
    subprocess.run(['bash','run.sh','relit.exe'],cwd=lab,check=True)
    proof=dict(**spec,binary=binary,results={n:sha(lab/n) for n in OUTPUTS},
               blocks=counts,candidate=candidate)
    (lab/'proof.json').write_text(json.dumps(proof,sort_keys=True))


def check(opt):
    lab=opt.lab
    proof=read(lab/'proof.json')
    spec=reference(opt.bundle,opt.base,opt.control)
    require(proof==dict(**spec,binary={k:sha(lab/k) for k in BUILD},
                        results={n:sha(lab/n) for n in OUTPUTS},blocks=proof['blocks'],
                        candidate={k:sha(lab/'gfx_r01'/k) for k in MAPS}),'changed evidence')
    require(all(sha(lab/k)==v for k,v in {**spec['maps'],**spec['files']}.items() if k!='test.c')
            and all(sha(lab/f)==proof['candidate'][k] for k,f in zip(MAPS,NICK)),
            'different replay data')
    check_mips(lab/'gfx_r01',opt.bundle/'gfx_r01',proof['blocks'])
    require((lab/'relit-test.txt').read_text().endswith('PASS\n') and
            (lab/'relit.bgra').stat().st_size==80*FRAME,'test incomplete')
    return [json.loads(s) for s in (lab/'relit.jsonl').read_text().splitlines()],proof


def analyse(lab,rows,proof):
    ref=read(BASE)
    prior={tuple(r[:2]):r[6] for r in ref['cases'] if r[2:6]==[60,1,0,0]}
    buf=np.memmap(lab/'relit.bgra',dtype=np.uint8,mode='r',shape=(80,180,320,4))
    offset=0
    scenes=[]
    names=['Старая кладка','Дерево']
    expected=[(f,w,p) for w in (640,1280,2560) for f in (1,2) for p in range(4)]
    for (f,w,p),row in zip(expected,rows,strict=True):
        require((f,w,p)==(row['family'],row['width'],row['path']),'out of order')
        modes=row['cases']
        require(len(modes)==(2 if p else 7),'missing control')
        a,b=modes[:2]
        require(row['common']+row['removed']==a['aba16'] and
                row['common']+row['created']==b['aba16'],'return accounting')
        if not p:
            require(modes[4]['aba8']==modes[4]['spike8']==0,'unstable constant surface')
            if w!=1280:
                require(prior[(f,w)]==a['aba16'],'moving wall reference changed')
        for s in modes:
            require(s['aba32']<=s['aba16']<=s['aba8']<=59*57600 and
                    s['spike16']<=s['spike8']<=59*57600 and s['peak']<=255,'bad frame metric')
        n=5 if not p and w!=1280 else 1
        images=buf[offset:offset+2*n].reshape(n,2,180,320,4)
        offset+=n*2
        require(np.all(images[:,:,:,:,3]==163),'changed alpha')
        light=images[:,:,:,:,:3].astype(np.int32)@np.array([19,183,54],np.int32)/256.
        def contrast(d):
            dx=np.abs(light[:,:,:,d:]-light[:,:,:,:-d]).mean(axis=(0,2,3))
            dy=np.abs(light[:,:,d:]-light[:,:,:-d]).mean(axis=(0,2,3))
            c=(dx+dy)*.5
            return dict(mean=c.round(6).tolist(),percent=round(float(100*(c[1]/c[0]-1)),4))
        delta=light[:,1]-light[:,0]
        row.update(contrast1=contrast(1),contrast5=contrast(5),frames_compared=n,
                   rms=round(float(np.sqrt(np.mean(delta**2))),4),
                   bias=round(float(delta.mean()),5),peak=round(float(np.max(np.abs(delta))),4))
        if n==5:
            frames=[dict(i=28+j,before=png(pair[0].tobytes()),after=png(pair[1].tobytes()))
                    for j,pair in enumerate(images)]
            scenes.append(dict(id=len(scenes)+1,title=names[f-1]+' · '+str(w)+' × '+str(w*9//16),
                               width=w,frames=frames,a=a['aba16'],b=b['aba16'],contrast=row['contrast1']['percent']))
    require(offset==80 and len(scenes)==4,'missing frames')
    totals={}
    for col in ('aba8','aba16','aba32','spike8','spike16','step16'):
        v=np.array([[m[col] for m in r['cases'][:2]] for r in rows])
        d=v[:,1]-v[:,0]
        totals[col]=dict(counts=v.sum(axis=0).tolist(),improved=int(sum(d<0)),
                         unchanged=int(sum(d==0)),increased=int(sum(d>0)))
    template=PAGE.read_text()
    dest=lab/'relit.html'
    summary=lab/'relit-01.json'
    require(template.count('@@DATA@@')==1 and not any(p.is_symlink() or
            (p.exists() and (not p.is_file() or p.stat().st_nlink!=1)) for p in (dest,summary)),
            'unsafe output')
    dest.write_text(template.replace('@@DATA@@',json.dumps(dict(cases=scenes),separators=(',',':'))))
    subprocess.run(['node',HERE/'check_relit_view.cjs',dest],check=True,timeout=60)
    data=dict(schema=1,template=sha(PAGE),viewer=sha(dest),gallery_frames=40,
              paths=['lateral','vertical','oblique','subpixel'],
              modes=['control','both','colour_only','normal_only','light_only','new_normal','new_colour'],
              measured_frames=61*sum(len(r['cases']) for r in rows),results_by_path=rows,totals=totals,
              review={k:sha(ROOT/k) for k in ('tests/relit.py','tests/check_relit_view.cjs','tests/road_lab.py')},
              installed=False,city_verified=False,**proof)
    summary.write_text(json.dumps(data,sort_keys=True,allow_nan=False)+'\n')
    print('returns',totals['aba16'],'max contrast drop',
          min(r['contrast1']['percent'] for r in rows),min(r['contrast5']['percent'] for r in rows),
          'max rms',max(r['rms'] for r in rows))


if __name__=='__main__':
    args=argparse.ArgumentParser(description=__doc__)
    for name in ('base','bundle','inventory','control','lab'):
        args.add_argument(name,type=lambda p:Path(p).resolve())
    args.add_argument('--review',action='store_true')
    opt=args.parse_args()
    require(os.getenv('ROME_TONE_GUARD')=='active' and lab_suite.idle(),'use tests/tone_checks.py')
    private(opt.lab)
    require(not any(opt.lab.is_relative_to(p) for p in (opt.bundle,opt.base,opt.control)),
            'invalid output location')
    if not opt.review:
        build(opt)
    rows,proof=check(opt)
    analyse(opt.lab,rows,proof)

"""Guarded input-locked A/B test over three real DXT pairs, for private labs only."""
import argparse
import json
import runpy
import os
from pathlib import Path
import shutil
import subprocess
import sys
import numpy as np

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from road_lab import require,sha,ROOT,read,FRAME,png,private,lab_suite
from waft_point import fixture
from waft_gpu import once
from pack_lab import VS

LIGHT=ROOT/'next/light'
BASE=ROOT/'docs/point-motion.json'
TEMPLATE=ROOT/'tools/ember_view.html'
NAMES=['0ee03349','37b3f468','09b78fe1','53d5ce92','570fea68','f7b6c587']
SOURCES=['next/light/sweep_apply.py','tools/next.py']+['tests/'+s for s in ('ember.c','ember_wall.hlsl','atmos.c','waft_point.py','waft_gpu.py',
                               'pack_lab.py','run.sh','launch.sh')]+[
         'next/light/'+k for k in ('waft.h','waft_math.h','waft_code.h','wf_sweep.h')]
BUILD=['wall.ps','wall.vs','ember.exe','test.c','waft.h','waft_math.h','waft_code.h',
       'wf_sweep.h','ember.c','run.sh','launch.sh']
OUT=['cost.csv','ember-test.txt','ember.jsonl','ember.bgra']


def inputs(bundle,preview):
    base=read(BASE)
    pack=read(bundle/'pack.json')
    code={n:sha(ROOT/n) for n in SOURCES}
    require(pack['module_sha256']==base['candidate']==sha(bundle/'dist/gfx_roma01.dll') and
            base['math_headers'][1]==code['next/light/waft_math.h'] and
            all(base['inputs'][Path(k).name]==v for k,v in code.items() if Path(k).name in base['inputs']),
            'wrong particle baseline')
    maps={k+'.tex':pack['files'][k+'.tex']['result'] for k in NAMES}
    require(all(sha(bundle/'gfx_r01'/k)==v for k,v in maps.items()),'different DXT input')
    candidate=read(preview/'dist/candidate.json')
    probe=sha(preview/'dist/gfx_roma01.dll')
    require(candidate['sweep'] and candidate['version']=='y9' and candidate['sha256']==probe and
            probe!=base['candidate'] and candidate['layers']==['flame','redraw','surfaces','dressing','light','paving','pools','houses','props','grade','plaster','loops','banktext','holds','shadow','shade','pots','vitals','tail','hay','horizon','mend','sky','veil','spill','field','mirror','reach','lod'],
            'experimental build required')
    headers={k:sha(preview/'gfx'/k) for k in ('waft.h','waft_math.h','wf_sweep.h','waft_code.h')}
    return dict(control=sha(BASE),module=base['candidate'],sources=code,maps=maps,
                preview=probe,headers=headers)


def build(lab,bundle,preview):
    require(not os.path.lexists(lab),'new private location required')
    spec=inputs(bundle,preview)
    lab.mkdir(mode=0o700)
    for k in spec['maps']:
        shutil.copyfile(bundle/'gfx_r01'/k,lab/k)
    for src in (LIGHT/'waft_code.h',HERE/'ember.c',HERE/'run.sh',HERE/'launch.sh'):
        shutil.copyfile(src,lab/src.name)
    s=once(fixture(),'waft_point.c','ember.c')
    s=once(s,'point-test.txt','ember-test.txt')
    (lab/'test.c').write_text(once(s,'    points();','    runEmber();'))
    # Obtain the actual optional build headers from the same pure patch path.
    for n in ('waft_math.h','waft.h'):
        shutil.copyfile(LIGHT/n,lab/n)
    runpy.run_path(str(LIGHT/'sweep_apply.py'))['apply'](lab)
    ref={name:sha(lab/name) for name in ('waft.h','waft_math.h','wf_sweep.h','waft_code.h')}
    require(ref==spec['headers'],'staged renderer differs')
    # Only the lab carries A/B switching, measurement and readback hooks.
    h=(lab/'waft.h').read_text()
    h=once(h,'static WfExposure wfExposure;','''static WfExposure wfExposure;
static WfVertex rawQuads[6*wfQuads];
static int sweep_enabled,checking;
static unsigned changedQuads;''')
    h=once(h,'    wfSweepOpen(&wfExposure,','    if(sweep_enabled)wfSweepOpen(&wfExposure,')
    draw='wfSweepQuads(&wfExposure,wfCount,rank+i,&view,vertices,count,sweepIds);'
    h=once(h,'        '+draw,'''        if(sweep_enabled){
            if(checking) memcpy(rawQuads,vertices,count*sizeof(*vertices));
            changedQuads+='''+draw+'''
        }''')
    (lab/'waft.h').write_text(h)
    for stage,source in [('vs',VS),('ps',(HERE/'ember_wall.hlsl').read_text())]:
        subprocess.run(['vkd3d-compiler','-x','hlsl','-p',stage+'_3_0','-b','d3dbc',
                        '-e','main','-o',lab/('wall.'+stage),'-'],input=source.encode(),check=True)
    subprocess.run(['i686-w64-mingw32-gcc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                    '-msse2','-mfpmath=sse','-ffp-contract=off','-static','-Wl,--no-insert-timestamp',
                    'test.c','-o','ember.exe','-ld3d9','-luser32'],cwd=lab,check=True)
    binary={n:sha(lab/n) for n in BUILD}
    subprocess.run(['bash','run.sh','ember.exe'],cwd=lab,check=True)
    require(spec==inputs(bundle,preview) and all(sha(lab/k)==v for k,v in {**binary,**spec['maps']}.items()),
            'input changed during test')
    evidence=dict(**spec,binary=binary,outputs={n:sha(lab/n) for n in OUT})
    (lab/'proof.json').write_text(json.dumps(evidence,sort_keys=True))


def check(lab,bundle,preview):
    spec=inputs(bundle,preview)
    require(read(lab/'proof.json')==dict(**spec,binary={n:sha(lab/n) for n in BUILD},
            outputs={n:sha(lab/n) for n in OUT}) and
            all(sha(lab/k)==v for k,v in spec['maps'].items()),'different evidence')
    require((lab/'ember-test.txt').read_text().endswith('PASS\n') and
            (lab/'ember.bgra').stat().st_size==63*FRAME,'test incomplete')
    return [json.loads(s) for s in (lab/'ember.jsonl').read_text().splitlines()]


KEYS=('family','width','hz','fire','panel','reverse')
FIELDS=('energy','rgb','pixels','clipped','step8','step16','net8','net16','aba8','aba16','new16','gone16')


def validate(rows,lab):
    import itertools
    required=set(itertools.product((1,2,3),(640,2560),(30,60,144),(0,1),(0,1),(0,1)))
    for r in rows:
        key=tuple(r[k] for k in KEYS)
        require(key in required,'duplicate or invalid case')
        required.remove(key)
        n=r['frames']
        require(n==r['hz']+1 and 0<r['changed']<=(n-1)*30,'invalid count')
        base,a,b=r['modes']
        for m in (a,b):
            require(all(type(m[k]) is int and m[k]>=0 for k in FIELDS) and
                    0<m['hot']<=255 and not m['clipped'] and 0<m['peak']<=m['energy']<=m['rgb'] and
                    0<m['pixels']<=n*57600 and m['step8']>=m['step16'] and m['net8']>=m['net16'] and
                    m['aba8']>=m['aba16']==base['aba16']+m['new16']-m['gone16'] and
                    len(m['cpu_us'])==n and all(0<=v<1e6 for v in m['cpu_us']),'unverified counts')
        require(abs(b['energy']/a['energy']-1)<.01 and abs(b['rgb']/a['rgb']-1)<.01,
                'lost particle brightness')
    require(not required,'missing sequence')
    samples=np.loadtxt(lab/'cost.csv',delimiter=',')
    expected=set(itertools.product((640,2560),range(18),(0,1)))
    require(samples.shape==(72,5) and {tuple(r[:3]) for r in samples}==expected and
            np.isfinite(samples).all() and (samples[:,3:]>0).all(),'timestamp series')
    timing={}
    for width in (640,2560):
        timing[str(width)]=[]
        for mode in (0,1):
            values=samples[(samples[:,0]==width)&(samples[:,1]>=2)&(samples[:,2]==mode),3:]
            times=np.round(np.percentile(values,(50,95,100),axis=0),5)
            timing[str(width)].append(dict(cpu=times[:,0].tolist(),gpu=times[:,1].tolist()))
    return timing


def aggregate(rows):
    by={}
    for name in ('all',*KEYS):
        for key in sorted({r.get(name,'all') for r in rows}):
            part=[r for r in rows if r.get(name,'all')==key]
            stats={k:[sum(r['modes'][i][k] for r in part) for i in (1,2)] for k in FIELDS}
            stats['frames']=sum(r['frames'] for r in part)
            stats['without']=sum(r['modes'][0]['aba16'] for r in part)
            stats['changed_quads']=sum(r['changed'] for r in part)
            for k in ('net8','net16','aba16'):
                diffs=[r['modes'][2][k]-r['modes'][1][k] for r in part]
                stats[k+'_cases']=[sum(z<0 for z in diffs),diffs.count(0),sum(z>0 for z in diffs)]
            by[name if name=='all' else name+str(key)]=stats
    return by


def render(lab,rows):
    data=np.memmap(lab/'ember.bgra',dtype=np.uint8,mode='r',shape=(3,7,3,57600,4))
    scenes=[]
    for i,title in enumerate(('Старый камень','Дерево','Штукатурка')):
        row,=[r for r in rows if tuple(r[k] for k in KEYS)==(i+1,2560,30,1,0,0)]
        a,b=row['modes'][1:]
        values=data[i]
        require(np.array_equal(values[0,1],values[0,2]) and (values[1:,1]!=values[1:,2]).any() and
                np.all(values[:,:,:,3]==163) and np.all(values[:,:,:,:3]>=values[:,0:1,:,:3]) and
                not np.array_equal(values[0,0],values[-1,0]),'unexpected gallery values')
        for k,m in enumerate((a,b),1):
            signal=values[:,k,:,:3].astype(np.int32)-values[:,0,:,:3]
            sums=((signal@np.array([19,183,54],np.int32)+128)>>8).sum(axis=1)
            require(sums.min()>0 and sums.max()<=m['peak'] and signal.max()<=m['hot'],'incorrect crop')
        frames=[]
        for j,v in enumerate(values):
            # Centre the loupe on the largest single-channel change. With
            # no history the first image instead points to the brightest mote.
            delta=np.abs(v[1,:,:3].astype(np.int16)-v[2,:,:3]).max(axis=1)
            where=delta if delta.any() else (v[1,:,:3]-v[0,:,:3]).max(axis=1)
            y,x=divmod(int(where.argmax()),320)
            frames.append(dict(i=5*j,x=max(0,min(280,x-20)),y=max(0,min(156,y-12)),
                               change=int(delta.max()),plain=png(v[0].tobytes()),
                               before=png(v[1].tobytes()),after=png(v[2].tobytes())))
        scenes.append(dict(id=i+1,title=title,frames=frames,oldPeak=a['peak'],newPeak=b['peak'],
                           oldNet=a['net16'],newNet=b['net16']))
    template=TEMPLATE.read_text()
    dest=lab/'ember.html'
    summary=lab/'ember-01.json'
    require(template.count('@@DATA@@')==1 and not any(p.is_symlink() or
            (p.exists() and (not p.is_file() or p.stat().st_nlink!=1)) for p in (dest,summary)),
            'invalid output or viewer')
    dest.write_text(template.replace('@@DATA@@',json.dumps(dict(cases=scenes),separators=(',',':'))))
    subprocess.run(['node',HERE/'check_ember_view.cjs',dest],check=True,timeout=60)
    return sha(dest)


def companion(suite,preview):
    if suite is None:
        return None
    private(suite)
    probe=lab_suite.check(suite,preview/'dist')
    stats=read(suite/'suite.json')
    require(probe==stats['candidate'] and set(stats['fixtures'])==set(lab_suite.FIXTURES),
            'wrong companion build')
    for n in lab_suite.FIXTURES:
        result=lab_suite.interpret(n,(suite/(n+'-test.txt')).read_text(encoding='ascii',errors='replace'))
        require(json.loads(json.dumps(result))==stats['fixtures'][n],'different fixture result')
    return dict(candidate=probe,count=len(stats['fixtures']),inputs=sha(suite/'lab-build.json'),
                results=sha(suite/'suite.json'))


def report(lab,rows,suite):
    timing=validate(rows,lab)
    viewer=render(lab,rows)
    groups=aggregate(rows)
    require(all(groups[k]['net16'][0]>groups[k]['net16'][1] for k in ('reverse0','reverse1')),
            'no gain on holdout')
    compact=[]
    for r in rows:
        compact.append([r[k] for k in KEYS]+[r['modes'][0]['aba16']]+[
            [m[k] for k in FIELDS] for m in r['modes'][1:]])
    metadata=dict(schema=1,suite=suite,viewer=viewer,template=sha(TEMPLATE),gallery_frames=63,
        installed=False,city_verified=False,case_fields=[*KEYS,'plain_aba16','control','experiment'],
        measurement_fields=FIELDS,case_order=['lower','equal','higher'],cases=compact,
        totals=groups,timing_us=timing,timing_order=['p50','p95','max'],batch_size=32,
        review={k:sha(ROOT/k) for k in ('tests/ember.py','tests/check_ember_view.cjs','tests/road_lab.py')},
        **read(lab/'proof.json'))
    (lab/'ember-01.json').write_text(json.dumps(metadata,sort_keys=True,allow_nan=False)+'\n')
    print('cases',len(rows),'frames',groups['all']['frames'],'net16',groups['all']['net16'],
          'composite',groups['all']['aba16'])


if __name__=='__main__':
    args=argparse.ArgumentParser(description=__doc__)
    for name in ('bundle','preview','lab'):
        args.add_argument(name,type=lambda p:Path(p).resolve())
    args.add_argument('--review',action='store_true')
    args.add_argument('--suite',type=lambda s:Path(s).resolve())
    opt=args.parse_args()
    require(os.getenv('ROME_TONE_GUARD')=='active' and lab_suite.idle(),'use tests/tone_checks.py')
    private(opt.lab)
    require(not opt.lab.is_relative_to(opt.bundle) and not opt.lab.is_relative_to(opt.preview),'invalid output location')
    if not opt.review:
        build(opt.lab,opt.bundle,opt.preview)
    rows=check(opt.lab,opt.bundle,opt.preview)
    report(opt.lab,rows,companion(opt.suite,opt.preview))

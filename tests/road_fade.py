"""Verify the offline two-stream transition against the two-target paving control."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import numpy as np

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import road_route as control
from road_route import require,sha,ROOT,read,FRAME,road

BASE=ROOT/'docs/road-route-01.json'
PAGE=ROOT/'tools/fade_view.html'
NEW=['tests/road_fade.c','next/paving/rp_road_ramp.h','next/paving/rp_road_vs.h',
     'next/paving/rp_road_fade.h']
OUTPUTS=['fade.bgra','fade.jsonl','fade.txt']


def files():
    base=read(BASE)
    require(control.sources()==base['sources'],'reference changed')
    expected=control.checked_inputs()
    require(all(base['inputs'][k]==v for k,v in expected.items()),'different control inputs')
    return expected,dict(base['sources'],**{k:sha(ROOT/k) for k in NEW})


def run(source,lab):
    require(not os.path.lexists(lab),'new directory required')
    inputs,code=files()
    lab.mkdir(mode=0o700)
    for k,digest in inputs.items():
        src=HERE/k if k.endswith('.sh') else source/k
        require(sha(src)==digest,'unverified input '+k)
        shutil.copyfile(src,lab/k)
    subprocess.run(['i686-w64-mingw32-gcc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                    '-Wno-unused-function','-msse2','-mfpmath=sse','-ffp-contract=off','-static',
                    '-Wl,--no-insert-timestamp',HERE/'road_fade.c','-o','fade.exe','-ld3d9','-luser32'],
                   cwd=lab,check=True)
    inputs['fade.exe']=sha(lab/'fade.exe')
    subprocess.run(['bash','run.sh','fade.exe'],cwd=lab,check=True)
    require(all(sha(ROOT/k)==v for k,v in code.items()) and
            all(sha(lab/k)==v for k,v in inputs.items()),'changed during replay')
    outputs={k:sha(lab/k) for k in OUTPUTS}
    (lab/'proof.json').write_text(json.dumps(dict(inputs=inputs,sources=code,outputs=outputs)))


def validate(lab):
    proof=read(lab/'proof.json')
    expected,code=files()
    expected['fade.exe']=sha(lab/'fade.exe')
    require(proof['inputs']==expected and code==proof['sources'] and
            proof['outputs']=={k:sha(lab/k) for k in OUTPUTS} and
            all(sha(lab/k)==v for k,v in expected.items()),'different evidence')
    require((lab/'fade.txt').read_text().endswith('PASS two-stream activation\n'),'incomplete')
    rows=[json.loads(line) for line in (lab/'fade.jsonl').read_text().splitlines()]
    require(len(rows)==3 and (lab/'fade.bgra').stat().st_size==198*FRAME,'size mismatch')
    return rows,proof


def cost(samples):
    require(all(0<=x<1e6 for x in samples),'unexpected duration')
    return dict(n=len(samples),median=round(float(np.median(samples)),2),
                p95=round(float(np.percentile(samples,95)),2),max=max(samples))


def check_case(row,family):
    require(row['family']==family and row['shader']=='912e5cc4' and
            row['vertices']==read(BASE)['cases'][family-1]['vertices'],'different chart')
    warm=row['warm_us']
    require(len(warm)==(17,12,17)[family-1] and row['pair_frames']==2*len(warm) and
            row['pair_slices']==2*(len(warm)-4) and 0<row['max_spent']<=2600 and
            row['failures']==10 and row['built']==11 and row['outside_orders']==2 and
            row['transactions']==row['emitted']+row['fallback']+14 and row['emitted']==216,
            'scheduling or D3D9 state error')
    require(row['cpu_vs_gpu']==[[0,0,0]]*5,'two-stream and CPU controls disagree')
    t=np.arange(33)/32
    require(len(row['weights'])==33 and np.allclose(row['weights'],t*t*(3-2*t),rtol=0,atol=1e-8),
            'incorrect activation')
    q=np.asarray(row['range'])
    require(len(q)==193 and q[0]==q[-1]==1 and q[96]==0 and (q==0).sum()==row['zero'] and
            (q==1).sum()==row['full'] and np.all(np.diff(q[:97])<=0) and
            max(abs(np.diff(q)))<=.050001 and np.array_equal(q,q[::-1]) and not row['asymmetric'],
            'range or image drift')
    require(len(row['motion'])==4,'missing camera controls')
    for s in row['motion']:
        require(s['all']['n']==191*57600 and s['covered']['n']==s['depth']['n']>0 and
                0<=s['covered']['ge16']<=s['covered']['ge8']<=s['covered']['n'] and
                s['invalid']==s['jumps']==s['coincident8']==0 and
                s['edge']['n']==row['motion'][1]['edge']['n'],'motion coverage')
    costs={}
    for k,n in [('warm',len(warm)),('pair',4*len(warm)),('activation',33),('range',193)]:
        raw=row.pop(k+'_us')
        require(len(raw)==n,'missing times')
        costs[k]=cost(raw)
        if k=='pair':
            costs['pair_sum']=cost([round(a+b,2) for a,b in zip(raw[::2],raw[1::2])])
    costs['allocations']=warm[1:4]
    row['cpu_us']=costs
    row['range_peak_delta']=round(float(max(abs(np.diff(q)))),8)
    del row['weights'],row['range']


def static_scores(data):
    luma=(data[:,0,:,:3].astype(np.int32)@np.array([19,183,54],np.int32)+128)>>8
    z=data[:,1,:,0].astype(np.int16)
    d=np.abs(np.diff(luma,axis=0))
    single=np.abs(luma[-1]-luma[0])
    common=(z[1:]!=0)&(z[:-1]!=0)
    flip=(z[1:]!=0)^(z[:-1]!=0)
    dz=np.abs(np.diff(z,axis=0))
    require(common.any() and (z[0]!=z[-1]).any() and dz[common].max()<=1,'unexpected depth')
    scores=dict(total_abrupt=int(single.sum()),total_ramp=int(d.sum()),
                peak_sum=int(d.sum(axis=1).max()),peak=int(d.max()),common_peak=int(d[common].max()),
                common_ge8=int((d[common]>=8).sum()),coverage_flips=int(flip.sum()),
                depth_step_peak=int(dz[common].max()),depth_changed=int((z[0]!=z[-1]).sum()))
    for k in (4,8,16):
        steps=[0]+(d>=k).sum(axis=1).tolist()
        scores['ge'+str(k)]=dict(peak=max(steps),abrupt=int((single>=k).sum()),steps=steps)
    require(scores['ge8']['peak']<scores['ge8']['abrupt'] and
            scores['peak_sum']<scores['total_abrupt'],'no peak improvement')
    return scores


def report(lab,rows,proof):
    data=np.memmap(lab/'fade.bgra',dtype=np.uint8,mode='r',shape=(3,33,2,57600,4))
    scenes=[]
    for i,row in enumerate(rows):
        check_case(row,i+1)
        row['activation']=static_scores(data[i])
        scenes.append(dict(family=i+1,frames=[road.png(frame[0].tobytes()) for frame in data[i]],
                           **row['activation']['ge8']))
    target=lab/'fade.html'
    summary=lab/'road-fade-01.json'
    template=PAGE.read_text()
    require(template.count('@@DATA@@')==1 and not any(p.is_symlink() or
            (p.exists() and (not p.is_file() or p.stat().st_nlink!=1)) for p in (target,summary)),
            'invalid output or viewer')
    target.write_text(template.replace('@@DATA@@',json.dumps(dict(cases=scenes),separators=(',',':'))))
    subprocess.run(['node',HERE/'check_fade_view.cjs',target],check=True,timeout=60)
    total=[sum(r['motion'][i]['covered']['ge8'] for r in rows) for i in range(4)]
    result=dict(schema=1,control=sha(BASE),template=sha(PAGE),viewer=sha(target),
                review={k:sha(ROOT/k) for k in ('tests/road_fade.py','tests/check_fade_view.cjs',
                                                'tests/road_lab.py','tests/road_route.py')},
                vs='eccbb5a1',ps='11120388',frames=99,distance_frames=579,
                moving_ge8=dict(zip(('ramp','native','raised','switch'),total)),
                installed=False,city_verified=False,cases=rows,**proof)
    summary.write_text(json.dumps(result,sort_keys=True,indent=2,allow_nan=False)+'\n')
    print('activation',[(s['abrupt'],s['peak']) for s in scenes],'range',total)


if __name__=='__main__':
    args=argparse.ArgumentParser(description=__doc__)
    for name in ('source','lab'):
        args.add_argument(name,type=lambda p:Path(p).resolve())
    args.add_argument('--review',action='store_true')
    opt=args.parse_args()
    require(os.getenv('ROME_TONE_GUARD')=='active' and road.lab_suite.idle(),'use tests/tone_checks.py')
    road.private(opt.lab)
    require(not opt.lab.is_relative_to(opt.source),'invalid output location')
    if not opt.review:
        run(opt.source,opt.lab)
    rows,proof=validate(opt.lab)
    report(opt.lab,rows,proof)

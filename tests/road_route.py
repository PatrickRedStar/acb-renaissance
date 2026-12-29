"""Guarded D3D9 test of mapped source buffers, live state and two render targets."""
import argparse
import json
import os
from pathlib import Path
import shutil
import statistics
import subprocess
import sys
import numpy as np

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import road_lab as road
from road_lab import require,sha,ROOT,read,FRAME

PS_HASH='b30795e972c64a6578bc04a43fbb86877cb931b904c850790b28c8389c8c0896'
FILES=['tests/road_route.c','next/paving/rp_observe.h','next/paving/rp_unpack.h',
       'next/paving/rp_road_bind.h','next/paving/rp_road_device.h']
OUTPUTS=['route.bgra','route.txt','route.jsonl']
BASE=ROOT/'docs/road-01.json'


def sources():
    return dict(road.sources(),**{k:sha(ROOT/k) for k in FILES})


def checked_inputs():
    base=read(BASE)
    require(road.sources()==base['sources'],'different mesh generation')
    keys=set(road.LOCAL)|{k+'.tex' for k in road.OVERLAY}|{'run.sh','launch.sh','road.bin'}
    expected={k:base['inputs'][k] for k in keys}
    expected['wide.ps']=PS_HASH
    return expected


def run(lab,source,wide,tune=False):
    require(not os.path.lexists(lab) and not lab.is_relative_to(source) and
            not lab.is_relative_to(wide.parent),'new private location required')
    hashes=checked_inputs()
    code=sources()
    file='road_tuning.c' if tune else 'road_route.c'
    if tune:
        code['tests/'+file]=sha(HERE/file)
    lab.mkdir(mode=0o700)
    for k,digest in hashes.items():
        src=wide if k=='wide.ps' else HERE/k if k.endswith('.sh') else source/k
        require(sha(src)==digest,'unverified input '+k)
        shutil.copyfile(src,lab/k)
    subprocess.run(['i686-w64-mingw32-gcc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                    '-Wno-unused-function','-msse2','-mfpmath=sse','-ffp-contract=off','-static',
                    '-Wl,--no-insert-timestamp',HERE/file,'-o','route.exe','-ld3d9','-luser32'],
                   cwd=lab,check=True)
    hashes['route.exe']=sha(lab/'route.exe')
    subprocess.run(['bash','run.sh','route.exe'],cwd=lab,check=True)
    require(sha(HERE/file)==code['tests/'+file] and all(sha(ROOT/k)==v for k,v in code.items()) and all(sha(lab/k)==v for k,v in hashes.items()),'stale experiment')
    outputs={k:sha(lab/k) for k in (OUTPUTS[1:] if tune else OUTPUTS)}
    (lab/'proof.json').write_text(json.dumps(dict(inputs=hashes,sources=code,outputs=outputs)))


def validate(lab):
    proof=read(lab/'proof.json')
    expected=checked_inputs()
    expected['route.exe']=sha(lab/'route.exe')
    require(proof['inputs']==expected and sources()==proof['sources'] and
            proof['outputs']=={k:sha(lab/k) for k in OUTPUTS} and
            all(sha(lab/k)==v for k,v in expected.items()),'different evidence')
    require((lab/'route.txt').read_text().endswith('PASS mixed mesh substitution\n'),'incomplete')
    rows=[json.loads(line) for line in (lab/'route.jsonl').read_text().splitlines()]
    require(len(rows)==3 and (lab/'route.bgra').stat().st_size==120*FRAME,'size mismatch')
    return rows,proof


GRID=HERE/'road_tuning.c'
PAGE=ROOT/'tools/route_view.html'


def scan_grid(folder):
    road.private(folder)
    evidence=read(folder/'proof.json')
    expected=checked_inputs()
    expected['route.exe']=sha(folder/'route.exe')
    require(evidence['sources']=={**sources(),'tests/'+GRID.name:sha(GRID)}
            and evidence['inputs']==expected and all(sha(folder/k)==v for k,v in expected.items())
            and evidence['outputs']=={k:sha(folder/k) for k in OUTPUTS[1:]},'wrong calibration fixture')
    require((folder/'route.txt').read_text().endswith('PASS mixed mesh scan\n'),'unfinished scan')
    rows=[json.loads(line) for line in (folder/'route.jsonl').read_text().splitlines()]
    require(len(rows)==174,'missing grid rows')
    cells={}
    for entry in rows:
        k=(entry['passes'],entry['mode'])
        coord=(entry['family'],entry['path'])
        require(k[0] in (1,2,4,6) and 0<=k[1]<=7 and (k[0]==1 or k[1]>0)
                and entry['bias']==max(k[1]-1,0)/16 and coord[0] in (1,2,3) and coord[1] in (0,1)
                and coord not in cells.setdefault(k,{}) and entry['edges']==0 and
                0<entry['ge16']<=entry['ge8']<=entry['covered'] and
                entry['left130']+entry['rest']==entry['ge8'] and entry['energy']>entry['area']>100000,
                'wrong calibration cell')
        cells[k][coord]=entry
    require(len(cells)==29 and all(len(q)==6 for q in cells.values()),'uneven calibration')
    table=[]
    for (passes,mode),group in sorted(cells.items()):
        minimum=1.e6
        for coord,q in group.items():
            ref=cells[1,1][coord]
            minimum=min(minimum,(q['energy']*ref['area']/q['area']/ref['energy'])**.5)
        table.append(dict(passes=passes if mode else 0,bias=max(mode-1,0)/16,
                          contrast_min=round(minimum,6),
                          **{k:sum(r[k] for r in group.values()) for k in ('ge8','ge16','left130','rest')}))
    return cells,dict(executable=expected['route.exe'],results=evidence['outputs'],
                      fixture=sha(GRID),modes=table,frames=33*len(rows))


def check_path(item,number,index,cells):
    require(item['frames']==33 and 10000<item['changed']<=33*320*180 and
            1000<item['depth_changed']<=33*320*180 and item['lit']>100000,'inactive targets')
    for key in ('input','adapter'):
        s=item[key]
        require(s['invalid']==0 and s['all']['n']==31*320*180 and
                s['covered']['n']==s['depth']['n']>400000 and
                0<s['covered']['ge16']<=s['covered']['ge8']<=s['covered']['n'] and
                not s['holes'] and not s['edge']['n'],'coverage or edge instabilities')
        if index<2:
            cell=cells[(1,0) if key=='input' else (4,3)][number,index]
            require(all(cell[k]==s['covered'][k] for k in ('ge8','ge16')) and
                    cell['covered']==s['covered']['n'],'adapter differs from calibrated direct mesh')


def report(lab,grid):
    rows,proof=validate(lab)
    cells,tuning=scan_grid(grid)
    prior=read(BASE)['cases']
    data=(lab/'route.bgra').read_bytes()
    gallery=[]
    all_times=[]
    for i,(r,old) in enumerate(zip(rows,prior,strict=True)):
        require(all(r[k]==old[k] for k in ('family','stride','faces','vertices','triangles')) and
                r['family']==i+1 and r['vertices']>r['raised']>=r['vertices_above4']>
                r['vertices_above9']>500,'different input grid or missing elevation')
        require((r['reject'],r['interrupt'],r['forced'],r['cold'],r['submissions'])==(31,15,6,9,133)
                and r['snapshots']==(488,393,488)[i] and r['slices']==len(r['slice_us'])==(13,8,13)[i]
                and r['fallback_frames']==r['slices']+2,'incomplete route')
        times=r.pop('hit_us')
        require(len(times)==132 and min(times+r['slice_us']+[r['plan_us'],r['allocation_us']])>0,
                'invalid clock record')
        all_times.extend(times)
        r['hot_us']=summarize(times)
        case={k:r[k] for k in ('family','faces','triangles','slices')}
        case['paths']=[]
        require(len(r['paths'])==4,'wrong trajectory count')
        for path,item in enumerate(r['paths']):
            check_path(item,i+1,path,cells)
            if path>=2:
                continue
            frames=[]
            for n in range(5):
                start=((i*2+path)*5+n)*4
                shots=[data[j*FRAME:(j+1)*FRAME] for j in range(start,start+4)]
                planes=[np.frombuffer(raw,np.uint8).reshape(-1,4)[:,:3] for raw in shots]
                require(all(np.array_equal(p[:,0],p[:,1]) and np.array_equal(p[:,0],p[:,2])
                        for p in planes[2:]),'bad second output')
                require(all(np.count_nonzero(np.any(planes[q]!=planes[q+1],axis=1))>500 for q in (0,2)),
                        'empty comparison')
                frames.append([road.png(b) for b in shots])
            case['paths'].append(dict(before=item['input']['covered']['ge8'],
                                       after=item['adapter']['covered']['ge8'],samples=frames))
        gallery.append(case)
    scores={}
    for name,pairs in [('calibration',(0,1)),('additional',(2,3)),('all',(0,1,2,3))]:
        scores[name]={}
        for threshold in ('ge8','ge16'):
            pairs_ab=[[r['paths'][p][k]['covered'][threshold] for k in ('input','adapter')]
                      for r in rows for p in pairs]
            a,b=map(sum,zip(*pairs_ab))
            scores[name][threshold]=dict(native=a,adapter=b,worse=sum(y>x for x,y in pairs_ab))
    require(all(v['native']>v['adapter'] for v in scores['all'].values()),'aggregate motion regression')
    template=PAGE.read_text()
    require(template.count('@@DATA@@')==1,'unknown gallery')
    viewer=lab/'route.html'
    target=lab/'road-route-01.json'
    require(not viewer.is_symlink() and not target.is_symlink(),'unsafe output')
    viewer.write_text(template.replace('@@DATA@@',json.dumps(dict(cases=gallery),separators=(',',':'))))
    subprocess.run(['node',HERE/'check_route_view.cjs',viewer],check=True,timeout=60)
    data=dict(schema=1,scene='D3D9 synthetic packed charts, perspective camera, constant auxiliary maps',
              installed=False,city_verified=False,vs='eccbb5a1',ps='11120388',shots=120,
              paths=['tilt','slide','reverse tilt, new light','reverse slide, new light'],
              frames_each=33,comparisons=396,outputs=['colour','encoded depth'],passes=4,bias=.125,
              template=sha(PAGE),viewer=sha(viewer),control=sha(BASE),cases=rows,calibration=tuning,
              results=proof['outputs'],sources=proof['sources'],inputs=proof['inputs'],
              scores=scores,hot_us=summarize(all_times))
    target.write_text(json.dumps(data,indent=2,allow_nan=False)+'\n')
    print(scores)
    print(data['hot_us'])


def summarize(times):
    return dict(n=len(times),median=round(statistics.median(times),2),
                p95=sorted(times)[(95*len(times)+99)//100-1],peak=max(times))


if __name__=='__main__':
    args=argparse.ArgumentParser(description=__doc__)
    for name in ('source','wide','lab'):
        args.add_argument(name,type=lambda p:Path(p).resolve())
    args.add_argument('--review',action='store_true')
    group=args.add_mutually_exclusive_group(required=True)
    group.add_argument('--tune',action='store_true')
    group.add_argument('--grid',type=lambda p:Path(p).resolve())
    opt=args.parse_args()
    require(os.getenv('ROME_TONE_GUARD')=='active' and road.lab_suite.idle(),'use tests/tone_checks.py')
    road.private(opt.lab)
    require(not opt.lab.is_relative_to(opt.source) and not opt.lab.is_relative_to(opt.wide.parent)
            and (opt.tune or not opt.lab.is_relative_to(opt.grid)),'invalid output location')
    if not opt.review:
        run(opt.lab,opt.source,opt.wide,opt.tune)
    if opt.tune:
        print(scan_grid(opt.lab)[1]['frames'],'calibration frames')
    else:
        report(opt.lab,opt.grid)

"""Private mixed-paving replay. Keep the fixture files and local gallery out of Git."""
import argparse
import base64
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import zlib
import numpy as np

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from trim_sweep import ROOT,read,sha,require,lab_suite

LOCAL={
    'eccbb5a1.vs':'78807fb8c184f0588cdfe97a17381ce38dd28182f15ce05ee2b1053f85f35e49',
    'w_55b92664.tex':'78507a5878981db9631dd7fbee25a483591b5766c60976bb45185e5eadb701df',
    '329d5179.tex':'61f5c7c9a0da6fc090e85b9ba9f45f696978cbf7ac31ee740416e55b4dc36181',
    'ec862f5e.tex':'5ae7aaae20453674a94e2296022762a8b6ccf4a6723c31bbbb175a8a84e4a8e0'}
OVERLAY=('55b92664','672b6a85','25beef0d','a4ab8819','a81d52d0','58cfcca4')
FILES=['tests/road_gpu.c','tests/road.hlsl','tests/film_device.h','tests/trim_metric.h',
       'next/paving/rp_road.h','next/paving/paving_shader.h',
       'next/surfaces/stone_mesh.h','next/surfaces/stone_clay.h','next/surfaces/stone_tilt.h']
GALLERY=ROOT/'tools/road_view.html'
FRAME=320*180*4
ALTERNATES=('detail-grass.bgra','detail-dirt.bgra','detail-sand.bgra')


def sources():
    return {k:sha(ROOT/k) for k in FILES}


def private(folder):
    require(not folder.is_relative_to(ROOT) and not any((p/f).exists()
            for p in (folder,*folder.parents) for f in ('.git','ACBSP.exe','ACRSP.exe')),
            'use a private directory outside the game and repository')


def trial(opt):
    lab=opt.lab
    require(not os.path.lexists(lab) and not any(lab.is_relative_to(p)
            for p in (opt.bundle,opt.hd,opt.observer)),'fresh private test location required')
    docs=read(opt.bundle/'pack.json')['files']
    inputs={k:(opt.observer if k.endswith('.vs') else opt.hd)/k for k in LOCAL}
    accepted=dict(LOCAL)
    for key in OVERLAY:
        k=key+'.tex'
        inputs[k]=opt.bundle/'gfx_r01'/k
        accepted[k]=docs[k]['result']
    for name in ('run.sh','launch.sh'):
        inputs[name]=HERE/name
        accepted[name]=sha(HERE/name)
    source=sources()
    lab.mkdir(mode=0o700)
    for name,path in inputs.items():
        require(sha(path)==accepted[name],'wrong input '+name)
        shutil.copyfile(path,lab/name)
    subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main',
                    HERE/'road.hlsl','-o','road.bin'],cwd=lab,check=True)
    subprocess.run(['i686-w64-mingw32-gcc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                    '-Wno-unused-function','-msse2','-mfpmath=sse','-ffp-contract=off','-static',
                    '-Wl,--no-insert-timestamp',HERE/'road_gpu.c','-o','road.exe','-ld3d9','-luser32'],
                   cwd=lab,check=True)
    accepted.update({n:sha(lab/n) for n in ('road.bin','road.exe')})
    subprocess.run(['bash','run.sh','road.exe'],cwd=lab,check=True)
    require(source==sources() and all(sha(lab/k)==v for k,v in accepted.items()),'stale experiment')
    outputs={k:sha(lab/k) for k in ('road.bgra','road.jsonl','status.txt',*ALTERNATES)}
    (lab/'proof.json').write_text(json.dumps(dict(inputs=accepted,sources=source,outputs=outputs)))


def validate(lab):
    proof=read(lab/'proof.json')
    q=proof['inputs']
    require(set(q)==set(LOCAL)|{k+'.tex' for k in OVERLAY}|{'run.sh','launch.sh','road.bin','road.exe'}
            and set(proof['outputs'])=={'road.bgra','road.jsonl','status.txt',*ALTERNATES},'missing artifact')
    require(sources()==proof['sources'] and all(q[k]==v for k,v in LOCAL.items()),'input mismatch')
    for section in ('inputs','outputs'):
        require(all(Path(k).name==k and sha(lab/k)==v for k,v in proof[section].items()),'trace changed')
    require((lab/'status.txt').read_text().endswith('PASS mixed road\n'),'incomplete replay')
    rows=[json.loads(line) for line in (lab/'road.jsonl').read_text().splitlines()]
    require(len(rows)==3,'family count')
    for number,row in enumerate(rows):
        n=row['faces']
        d=row['div']
        require(row['family']==number+1 and n==(128,16,256)[number] and
                row['stride']==(24,28,24)[number] and 0<row['flat']<n,'layout')
        require(2<=d<=48 and row['vertices']==n*(d+1)*(d+2)//2<=34300 and
                row['triangles']==n*d*d<=64512,'density')
        require(0<row['raised']<row['vertices'] and 9<row['peak_mm']<=16.001,'crown')
        require(row['pixels']>35000 and row['blend']>5000 and not row['overlap'] and
                row['pixels']>=row['lifted']+row['blend'] and row['lifted']>=row['above4']>
                row['above9']>500 and not row['over'] and not row['level'],'depth cuts')
        require(len(row['delta'])==8 and max(row['delta'][:5]+row['delta'][7:])<=1
                and row['delta'][5]==0 and row['delta'][6]<=2,'attribute drift')
        require(len(row['motion'])==32 and len(row['mm'])==6 and row['mm'][:2]==[0,0]
                and sorted(row['mm'][2:])==[10,12,14,16] and row['peak_mm']==row['mm'][2],'missing control')
        step=row['slice_faces']
        require(len(row['build_us'])==11 and step==2600//((d+1)*(d+2)//2) and
                len(row['slices_us'])==(n+step-1)//step and min(row['build_us']+row['slices_us'])>0,'timing')
        for i,s in enumerate(row['motion']):
            require(s['invalid']==0 and s['all']['n']==47*320*180 and
                    s['covered']['n']==s['depth']['n']>1000000 and s['edge']['n']==s['isolated']+s['holes']
                    and 0<s['covered']['ge16']<=s['covered']['ge8']<=s['covered']['n'],'motion')
            require((s['depth']['peak']==0)==(i%8<2),'wrong geometry')
            base=row['motion'][i//8*8]
            require(s['edge']['n']==base['edge']['n'] and s['holes']==0,'edge instability')
            if i%8>=6:
                plain=row['motion'][i//8*8+2]
                require(s['depth']==plain['depth'] and s['edge']==plain['edge'] and
                        s['covered']['n']==plain['covered']['n'],'normal mip changed geometry')
    return rows,proof


def png(data):
    # Repack the native B8G8R8A8 readback. No image adjustments.
    def chunk(tag,body):
        return struct.pack('>I',len(body))+tag+body+struct.pack('>I',zlib.crc32(tag+body))
    rgb=bytearray(320*180*3)
    for i in range(3):
        rgb[i::3]=data[2-i::4]
    scan=b''.join(b'\0'+rgb[j:j+960] for j in range(0,len(rgb),960))
    raw=(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',320,180,8,2,0,0,0))+
         chunk(b'IDAT',zlib.compress(scan,6))+chunk(b'IEND',b''))
    return 'data:image/png;base64,'+base64.b64encode(raw).decode('ascii')


def detail(samples,reference):
    require(len(samples)==3*FRAME and samples[:FRAME]==reference,'different normal control')
    images=np.frombuffer(samples,np.uint8).reshape(3,180,320,4)
    require(np.array_equal(images[0,:,:,3],images[1,:,:,3]) and
            np.array_equal(images[0,:,:,3],images[2,:,:,3]),'coverage changed')
    # Measure high frequencies only on the stone half, ignoring silhouettes.
    rgb=images[:,:,:150,:3].astype(np.float64)
    lum=rgb@np.array([.0722,.7152,.2126])
    mask=images[0,:,:150,3]>0
    valid=mask[:-1,:-1]&mask[1:,:-1]&mask[:-1,1:]
    require(valid.sum()>10000,'small footprint')
    dx=np.diff(lum,axis=2)[:,:-1]
    dy=np.diff(lum,axis=1)[:,:,:-1]
    energy=np.sqrt(np.mean((dx*dx+dy*dy)[:,valid],axis=1))
    require(energy[0]>1,'empty baseline')
    return [dict(contrast=round(float(e/energy[0]),5),
                 error=round(float(np.abs(lum[k]-lum[0])[mask].mean()),5))
            for k,e in enumerate(energy)]


def metrics(row,mode):
    results=[]
    for i in range(0,32,8):
        baseline=row['motion'][i]['covered']
        chosen=row['motion'][i+mode]['covered']
        results.append((baseline['ge8'],chosen['ge8']))
    return [sum(x for x,_ in results),sum(y for _,y in results),sum(y>x for x,y in results)]


def export(lab):
    rows,proof=validate(lab)
    raw=(lab/'road.bgra').read_bytes()
    require(len(raw)==27*FRAME,'readback length')
    cases=[]
    for i,row in enumerate(rows):
        case={k:row[k] for k in ('family','faces','vertices','triangles','peak_mm','above4','above9')}
        case['views']=[]
        case['events']=[metrics(row,k) for k in (2,6,7)]
        row['changed']=[]
        row['detail']=[]
        samples=(lab/ALTERNATES[i]).read_bytes()
        require(len(samples)==9*FRAME,'sample size')
        for j in range(3):
            start=9*i+3*j
            shots=[raw[f*FRAME:(f+1)*FRAME] for f in range(start,start+3)]
            group=samples[j*3*FRAME:(j+1)*3*FRAME]
            row['detail'].append(detail(group,shots[1]))
            diff=sum(x!=y for x,y in zip(memoryview(shots[0]).cast('I'),memoryview(shots[1]).cast('I')))
            require(diff>500 and max(shots[2][2::4])>200,'no visible effect')
            row['changed'].append(diff)
            case['views'].append([png(r) for r in shots+[group[FRAME:2*FRAME],group[2*FRAME:]]])
        case['contrast']=[[round(100*t['contrast'],1) for t in view] for view in row['detail']]
        cases.append(case)
    for key in ('ge8','ge16'):
        base,selected=(sum(r['motion'][i+k]['covered'][key] for i in range(0,32,8) for r in rows)
                       for k in (0,6))
        require(selected<base,'aggregate temporal regression')
    require(min(v[1]['contrast'] for row in rows for v in row['detail'])>.94,'excess contrast loss')
    template=GALLERY.read_text()
    require(template.count('@@DATA@@')==1,'wrong template')
    viewer=lab/'road.html'
    require(not viewer.is_symlink() and not (lab/'road-01.json').is_symlink(),'unsafe report')
    viewer.write_text(template.replace('@@DATA@@',json.dumps(dict(cases=cases),separators=(',',':'))))
    subprocess.run(['node',HERE/'check_road_view.cjs',viewer],check=True,timeout=60)
    summary=dict(schema=1,scene='D3D9 synthetic packed charts, local mixed VS, diagnostic PS',
                 installed=False,city_verified=False,vs='eccbb5a1',frames=49,shots=45,chosen=6,
                 paths=['turn','slide','turn opposite light','diagonal opposite slide'],
                 modes=['native','flat','12 mm','10 mm','14 mm','16 mm','12 mm +0.125','12 mm +0.25'],
                 sources=proof['sources'],inputs=proof['inputs'],results=proof['outputs'],
                 template=sha(GALLERY),viewer=sha(viewer),cases=rows)
    (lab/'road-01.json').write_text(json.dumps(summary,indent=2,allow_nan=False)+'\n')
    print([(r['above4'],r['above9'],r['changed']) for r in rows])


if __name__=='__main__':
    args=argparse.ArgumentParser(description=__doc__)
    for name in ('observer','hd','bundle','lab'):
        args.add_argument(name,type=lambda p:Path(p).resolve())
    args.add_argument('--review',action='store_true',help='Only recheck a completed run and rebuild its gallery')
    opt=args.parse_args()
    require(os.getenv('ROME_TONE_GUARD')=='active' and lab_suite.idle(),'use tests/tone_checks.py')
    private(opt.lab)
    require(not any(opt.lab.is_relative_to(p) for p in (opt.bundle,opt.hd,opt.observer)),
            'report must be outside source inputs')
    if not opt.review:
        trial(opt)
    export(opt.lab)

"""Separate changes in footprint and position on all 65536 texels of a roof."""
from itertools import product
from pathlib import Path
import argparse
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import zinc_fit as fit
from atlas_mix import m,pack_lab,mix
from metal_lab import PAIR,PROJECTIONS,shader_checks
import cliff_sweep

FILES={**cliff_sweep.FILES,'mix_motion.h':'zinc_motion.h'}
LIGHTS=tuple(cliff_sweep.LIGHTS)
PATHS=('near_lod','far_lod','wide_lod','pan_top','pan_fine','pan_medium','pan_low','pan_tail')
CHANNELS=('diffuse','direct_specular','combined')
SAMPLES=7*512*128


def validate(record):
    keys=list(product(range(4),range(4),range(8),range(3)))
    m.check(len(record)==len(keys),'Incomplete roof measurements')
    for r,key in zip(record,keys):
        m.check(set(r)=={'light','view','path','channel','changed','vs_initial','stats','bins'} and
                tuple(mix.integer(r[k],7) for k in ('light','view','path','channel'))==key,
                'Wrong sweep order or fields')
        stats,bins,changed=r['stats'],r['bins'],r['changed']
        m.check(len(stats)==len(changed)==3 and len(bins)==8 and
                sum(mix.integer(x,SAMPLES) for x in bins)==SAMPLES,'Invalid event counts')
        for k,(count,total,peak) in enumerate(stats):
            mix.integer(count,SAMPLES)
            mix.integer(total,SAMPLES*255)
            mix.integer(peak,255)
            m.check(count==sum(n for b,n in enumerate(bins) if b&(1<<k)) and
                    (count>0)==(peak>=8) and peak+max(count-1,0)*8<=total<=count*peak+(SAMPLES-count)*min(7,peak),
                    'Bad response statistic')
            if not mix.integer(changed[k],9*512*128):
                m.check(stats[k]==stats[0] and all(not n or (b>>k)&1==b&1 for b,n in enumerate(bins)),
                        'Unchanged response disagrees with control')
        if not mix.integer(r['vs_initial'],9*512*128):
            m.check(stats[1]==stats[2] and changed[1]==changed[2] and
                    all(not n or (b>>1)&1==(b>>2)&1 for b,n in enumerate(bins)),
                    'Unchanged variant disagrees with control')
        m.check(changed[0]==0 and (r['path']!=7 or not any(changed)) and
                (r['path'] not in (3,7) or not r['vs_initial']),'Top or tail changed')


def aggregate(records):
    out=cliff_sweep.total(records)
    out.update(sweeps=len(records),samples=len(records)*SAMPLES,
               changed_vs_initial=sum(r['vs_initial'] for r in records))
    return out


def describe(records):
    validate(records)
    out={}
    for path,which in [('fixed_uv',(0,1,2)),('fixed_mip',(4,5,6)),('top',(3,)),('tail',(7,))]:
        rows=[r for r in records if r['path'] in which]
        out[path]={tag:aggregate([r for r in rows if r['channel']==k]) for k,tag in enumerate(CHANNELS)}
    out['paths']={name:aggregate([r for r in records if r['channel']==2 and r['path']==j])
                  for j,name in enumerate(PATHS)}
    out['by_light']={name:aggregate([r for r in records if r['channel']==2 and r['light']==j
                                     and r['path'] not in (3,7)]) for j,name in enumerate(LIGHTS)}
    out['projections']={name:aggregate([r for r in records if r['channel']==2 and r['view']==j
                                        and r['path'] not in (3,7)]) for j,name in enumerate(PROJECTIONS)}
    out['active']=aggregate([r for r in records if r['channel']==2 and r['path'] not in (3,7)])
    out['regressions']=[dict(light=LIGHTS[r['light']],projection=PROJECTIONS[r['view']],
                             path=PATHS[r['path']],stats=r['stats']) for r in records
                        if r['channel']==2 and r['stats'][2][0]>r['stats'][1][0]]
    return out


def shader():
    code=subprocess.run(['vkd3d-compiler','-x','hlsl','-p','ps_3_0','-b','d3dbc','-o','-'],
                        input=(HERE/'zinc.hlsl').read_bytes(),stdout=subprocess.PIPE,check=True).stdout
    words=struct.unpack('<%dI'%(len(code)//4),code)
    asm=subprocess.run(['vkd3d-compiler','-x','d3dbc','-b','d3d-asm'],
                       input=code,stdout=subprocess.PIPE,check=True).stdout
    m.check(words[0]==0xffff0300 and words[-1]==0xffff and asm.count(b'texld')==4 and
            sorted(re.findall(rb'^texldl .*?, s(\d+)$',asm,re.M))==[b'0',b'0',b'1',b'2'],
            'Expected four explicit samples')
    return 'static const DWORD zinc_code[]={'+','.join('0x%08x'%w for w in words)+'};\n'


def archive(shaders):
    info=shader_checks(shaders)
    evidence=HERE.parent/'docs/zinc-calls.json'
    audit=m.read(evidence)
    m.check(audit['s2']=={PAIR[0]:837} and audit['unknown_ps']==info['unknown'] and
            audit['roof_with_film_ps_vs']==0 and audit['other_reads']=={'unused':7451,'unknown':1230},
            'Different texture usage')
    for key in info['verified']:
        raw=(shaders/(key+'.ps')).read_bytes()
        asm=subprocess.run(['vkd3d-compiler','-x','d3dbc','-b','d3d-asm'],input=raw,
                           stdout=subprocess.PIPE,check=True,timeout=10).stdout.decode()
        m.check(len(re.findall(r'^texld .*?, s2$',asm,re.M))==1 and
                re.search(r'^texld (r\d+)\.xyzw, v0\.xyzw, s2\nmul r\d+\.xyz, \1\.xyzw, c135\.xyzw$',asm,re.M)
                and re.search(r'^pow .*?, c136\.x$',asm,re.M) and re.search(r'^lrp .*?, c138\.x$',asm,re.M),
                'Unexpected highlight path')
    return m.sha(evidence)


def prepare(base,overlay,initial,dest,inventory,header,files=FILES):
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        folder=Path(tmp)
        for k,name in files.items():
            shutil.copyfile(HERE/name,folder/k)
        (folder/'zinc_program.h').write_text(header)
        old=pack_lab.HERE
        try:
            pack_lab.HERE=folder
            pack_lab.prepare(base,overlay,dest,[':'.join(PAIR)],inventory,mix=True)
        finally:
            pack_lab.HERE=old
    shutil.copyfile(initial,dest/'gfx_hd/ff00fe01.tex')
    with (dest/'zinc_program.h').open('x') as out:
        out.write(header)


def inputs(dest,rows,manifest,original,header,files=FILES):
    data=m.verify_inputs(dest,rows,manifest)
    m.check(data['mix']=={k:m.sha(HERE/f) for k,f in files.items() if k in ('pack_gpu.c','motion_metric.h','mix_motion.h','pack_lab.py')}
            and m.sha(dest/'gfx_hd/ff00fe01.tex')==original and
            data['fixture_sha256']==m.sha(dest/'fixture.h') and
            data['layer_sha256']==m.sha(dest/'overlay_layer.h')==pack_lab.digest(pack_lab.layer()) and
            m.sha(dest/'zinc_program.h')==pack_lab.digest(header.encode()),'Different lab inputs')
    return data


def main(argv):
    arg=argparse.ArgumentParser(description=__doc__)
    for name in ('layer','inventory','candidate','shaders','output'):
        arg.add_argument(name,type=Path)
    opt=arg.add_mutually_exclusive_group(required=True)
    opt.add_argument('--run',action='store_true')
    opt.add_argument('--verify',action='store_true')
    a=arg.parse_args(argv)
    m.check(not a.run or os.getenv('ACB_MATRIX_GUARD')=='active','Use tools/pack_guard.py matrix zinc')
    root=a.output.resolve()
    roots=[HERE.parent,a.layer.resolve(),a.shaders.resolve().parent,a.candidate.resolve(),a.inventory.resolve().parent]
    m.check(not a.output.is_symlink() and not any(root.is_relative_to(p) for p in roots)
            and not any((d/'.git').exists() or (d/'ACBSP.exe').exists() or (d/'ACRSP.exe').exists()
                        for d in (root,*root.parents)), 'Use a separate private folder')
    pack,base,rows,manifest=fit.source(a.layer.resolve())
    alt,proof=fit.validate(pack,base,rows,manifest,a.candidate,a.inventory)
    meta=a.candidate/'zinc-fit-01.json'
    m.check(proof==m.read(meta),'Different rebuild')
    expected=archive(a.shaders)
    header=shader()
    if a.run:
        root.parent.mkdir(parents=True,exist_ok=True)
        prepare(base,a.candidate/'gfx_r01',pack/'gfx_r01'/fit.N,root,a.inventory,header)
    doc=inputs(root,rows,alt,manifest[fit.N]['result'],header)
    if a.run:
        m.wait_idle()
        with (root/'run.log').open('xb') as log:
            rc=subprocess.run(['bash','run.sh','pack.exe'],cwd=root,stdout=log,stderr=subprocess.STDOUT).returncode
        if rc:
            sys.exit(rc)
        m.check(doc==inputs(root,rows,alt,manifest[fit.N]['result'],header),'Inputs changed')
    check=m.measurements(root,rows,doc)
    ppm='pair-'+PAIR[0]+'.ppm'
    m.check(m.sha(root/ppm)==m.sha(base.parent/ppm),'Top preview changed')
    counts=re.findall(r'^zinc reference=(\d+) bright=(\d+) peak=(\d+)$',(root/'run.log').read_text(),re.M)
    m.check(len(counts)==1,'Incomplete shader checks')
    points,bright,peak=map(int,counts[0])
    m.check(points==107520 and 0<bright<=points and 0<=peak<=2,'Bad direct-light response')
    m.check((root/'planes.rgb').stat().st_size==384*512*128*3,'Incomplete gallery')
    records=mix.read(root,'zinc.jsonl')
    report=dict(schema=1,lab_only=True,release_pairs_added=0,fit=m.sha(meta),calls=expected,
                program=doc['exe_sha256'],shader=m.sha(HERE/'zinc.hlsl'),fixture=m.sha(HERE/'zinc_motion.h'),
                raw=m.sha(root/'zinc.jsonl'),planes=m.sha(root/'planes.rgb'),probes=check['probes'],
                cpu_points=points,specular_points=bright,peak_error=peak,
                variants=['base','initial','filtered'],stat=['count','sum','peak'],threshold=8,
                samples_per_sweep=SAMPLES,light_order=list(LIGHTS),projection_order=list(PROJECTIONS),
                levels=[0,.75,1.5,2,2.5,3,3.5,4],**describe(records))
    target=root/'zinc-01.json'
    if a.run:
        with target.open('x') as out:
            json.dump(report,out,indent=2,allow_nan=False)
            out.write('\n')
    else:
        m.check(not target.is_symlink() and m.read(target)==report,'Different zinc report')
    print('points',points,bright,peak)
    print(report['active'])


if __name__=='__main__':
    main(sys.argv[1:])

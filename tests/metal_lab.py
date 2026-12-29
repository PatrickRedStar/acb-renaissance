"""Verify the double normal read from private shaders and run synthetic projections."""
from itertools import product
from pathlib import Path
import argparse
import json
import os
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import atlas_mix
from atlas_mix import m, mix, pack_lab
from atlas_slots import constant_axis, trace, fnv

PAIR = ('e8a3f3e4','efd0a900')
PROJECTIONS = ('same','offset','half_speed','rotate')
PATHS = ('near','unit','transition','tail')
LIGHTS = tuple(m.SUNS)


def program(lines):
    m.check(trace(lines)=='dual_blend','Expected two normal reads')
    m.check(any(re.fullmatch(r'texld r\d+\.xyzw, v0\.xyzw, s1',s) for s in lines),
            'Color is not sampled at original UV')
    # Resolve the affine input and blend coefficients from literal definitions.
    literal = {}
    for line in lines:
        if match := re.fullmatch(r'def (c\d+) = (.*)',line):
            literal[match[1]] = tuple(float(n) for n in match[2].split(', '))
    def values(src):
        name, mask = src.split('.')
        return [literal[name]['xyzw'.index(c)] for c in mask]
    taps = [i for i,line in enumerate(lines) if line.startswith('texld ') and line.endswith(', s0')]
    start = taps[0]-3
    x = re.fullmatch(r'mad (r\d+)\.xyz, v0\.xyxw, (c\d+\.\w+), (c\d+\.\w+)',lines[start])
    m.check(x and values(x[2])[:3]==[1,1,0] and values(x[3])[:3]==[0,0,1] and
            taps[1]==taps[0]+3,'Unknown UV projection')
    for i,base in zip(taps,(128,131)):
        uv = lines[i].split(', ')[1].split('.')[0]
        for j,c in enumerate('xy'):
            m.check(lines[i-2+j]==f'dp3 {uv}.{c}, {x[1]}.xyzw, c{base+j}.xyzw','Different UV rows')
    k = taps[-1]+1
    m.check(values(lines[k].split(', ')[1])==[.5] and values(lines[k+2].split(', ')[-1])==[-.5],
            'Unknown blend weight or bias')
    r = lines[k+2].split(',')[0].split()[1]
    xy = r.split('.')[0]
    m.check(lines[k+3]==f'add {r}, {xy}.xyzw, {xy}.xyzw','Unexpected normal scale')
    for i in range(k+4,min(len(lines)-2,k+12)):
        q = re.fullmatch(r'dp2add (r\d+\.x), (r\d+)\.(\w+), -\2\.\3, (c\d+\.\w)',lines[i])
        if q and q[2]==xy and q[3][:2]==r.split('.')[1] and values(q[4])==[1]:
            m.check(lines[i+1:i+3]==[f'{op} {q[1]}, {q[1]}' for op in ('rsq','rcp')],
                    'Unexpected normal reconstruction')
            return
    raise ValueError('Missing normal depth')


def shader_checks(path):
    entry = m.read(HERE.parent/'docs/atlas-draws.json')['pairs'][PAIR[0]]
    result = {}
    for signature,n in entry['ps_vs_calls'].items():
        ps,vs = signature.split('/')
        m.check(vs=='3ca97557','Unexpected vertex program')
        if ps=='00000000':
            continue
        p = path/(ps+'.ps')
        m.check(not p.is_symlink() and p.is_file() and 4<=p.stat().st_size<=65536,'Missing private shader')
        raw = p.read_bytes()
        m.check(fnv(raw)==ps,'Different shader')
        asm = subprocess.run(['vkd3d-compiler','-x','d3dbc','-b','d3d-asm'],input=raw,
                             stdout=subprocess.PIPE,check=True,timeout=10).stdout
        program(asm.decode().splitlines())
        result[ps] = n
    m.check(result=={'8fcb8f22':364,'750e0d5e':325},'Different program coverage')
    return dict(verified=result, unknown=entry['calls']-sum(result.values()), projected_rows=[128,129,131,132],
                weight=.5, live_constants=False, scene_capture=False)


def validate(records):
    keys = list(product(range(4),range(4),range(3)))
    m.check(len(records)==len(keys),'Incomplete projection study')
    for r,key in zip(records,keys):
        m.check(set(r)=={'projection','path','light','changed','stats','bins'},'Unknown fields')
        m.check(tuple(mix.integer(r[k],3) for k in ('projection','path','light'))==key,'Wrong sweep order')
        stats,bins,changed = r['stats'],r['bins'],r['changed']
        m.check(len(stats)==len(changed)==4 and len(bins)==16 and
                sum(mix.integer(v,mix.SAMPLES) for v in bins)==mix.SAMPLES,'Bad histogram')
        for bit,s in enumerate(stats):
            mix.distribution(s)
            m.check(s[0]==sum(v for b,v in enumerate(bins) if b & (1<<bit)),'Wrong event count')
            if not mix.integer(changed[bit],5*256**2):
                m.check(s==stats[0] and all(not n or (b>>bit)&1==b&1 for b,n in enumerate(bins)),
                        'Different metrics on unchanged pixels')
        m.check(changed[0]==0 and (r['path']!=3 or not any(changed)),'Unexpected tail change')
    m.check(all(sum(r['changed'][v] for r in records)>0 for v in (1,2,3)),'Missing visual intervention')


def summary(records):
    validate(records)
    out = dict(projections=list(PROJECTIONS),paths=list(PATHS),lights=list(LIGHTS),variants=list(mix.MIXES),
               changed_pixels_per_sweep=5*256**2,threshold=mix.THRESHOLD,
               samples_per_sweep=mix.SAMPLES, stats=['count','sum','peak'])
    active = [r for r in records if r['path']!=3]
    for name,group in [('active',active), ('tail',[r for r in records if r['path']==3])]:
        out[name] = dict(mix.totals(group), changed=[sum(col) for col in zip(*(r['changed'] for r in group))])
    out['sweeps'] = [dict(projection=PROJECTIONS[r['projection']], path=PATHS[r['path']],
                          light=LIGHTS[r['light']],changed=r['changed'],stats=r['stats'],
                          added=sum(r['bins'][8::2]),removed=sum(r['bins'][1:8:2])) for r in records]
    return out


def main(argv):
    arg = argparse.ArgumentParser(description=__doc__)
    for name in ('layer','inventory','shaders','output'):
        arg.add_argument(name,type=Path)
    opt = arg.add_mutually_exclusive_group(required=True)
    opt.add_argument('--run',action='store_true')
    opt.add_argument('--verify',action='store_true')
    a = arg.parse_args(argv)
    m.check(not a.run or os.getenv('ACB_MATRIX_GUARD')=='active','Use tools/pack_guard.py matrix metal')
    root = a.output.resolve()
    roots = [HERE.parent,a.shaders.resolve().parent,a.layer.resolve(),a.inventory.resolve().parent]
    m.check(not a.output.is_symlink() and not any(root.is_relative_to(p) for p in roots)
            and not any((d/'.git').exists() or (d/'ACBSP.exe').exists() or (d/'ACRSP.exe').exists()
                        for d in (root,*root.parents)), 'Use a separate private folder')
    pack,manifest,_,refs = atlas_mix.references(a.layer.resolve())
    rows = [r for batch in m.batches(pack) for r in batch if r['diffuse']==PAIR[0]]
    m.check(len(rows)==1 and rows[0]['normal']==PAIR[1],'Different material assignment')
    source = refs['main']/'gfx_hd'
    archive = shader_checks(a.shaders)
    if a.run:
        pack_lab.prepare(source,pack/'gfx_r01',root,[':'.join(PAIR)],a.inventory,metal=True)
    def inputs():
        data = m.verify_inputs(root,rows,manifest)
        m.check(data['metal']=={f:m.sha(HERE/f) for f in pack_lab.METAL_FILES} and
                data['layer_sha256']==m.sha(root/'overlay_layer.h')==pack_lab.digest(pack_lab.layer()) and
                data['fixture_sha256']==m.sha(root/'fixture.h'),'Changed experiment')
        return data
    proof = inputs()
    for sub in ('gfx_hd','gfx_r01'):
        axis = constant_axis(root/sub/(PAIR[1]+'.tex'))
        m.check(axis['packing']=='RG' and not axis['nonunit'],'Unexpected alpha')
    if a.run:
        m.wait_idle()
        with (root/'run.log').open('xb') as log:
            rc = subprocess.run(['bash','run.sh','pack.exe'],cwd=root,stdout=log,stderr=subprocess.STDOUT).returncode
        if rc:
            sys.exit(rc)
        m.check(inputs()==proof,'Changed during measurement')
    static = m.measurements(root,rows,proof)
    m.check(static['rows']==[r for r in m.read(refs['main']/'verified.json')['rows']
                             if r['diffuse']==PAIR[0]],'Unmatched static readback')
    checks = re.findall(r'^dual reference=(\d+) distinct=(\d+) peak=(\d+)$',(root/'run.log').read_text(),re.M)
    m.check(len(checks)==1,'Incomplete control')
    tested,distinct,peak = map(int,checks[0])
    m.check(tested==161280 and 0<distinct<=tested and 0<=peak<=2,'Invalid lighting control')
    records = mix.read(root,'metal.jsonl')
    report = dict(schema=1,lab_only=True,release_pairs_added=0,pair=list(PAIR),reference=atlas_mix.CONTROL,
                  archive=archive,program=proof['exe_sha256'],fixture=proof['fixture_sha256'],
                  inventory=m.sha(a.inventory),probes=static['probes'],point_checks=tested,
                  distinct_normal_reads=distinct,peak_channel_error=peak,swaps=12,
                  **summary(records))
    target = root/'metal-01.json'
    if a.run:
        with target.open('x') as out:
            json.dump(report,out,indent=2,allow_nan=False)
            out.write('\n')
    else:
        m.check(not target.is_symlink() and m.read(target)==report,'Different projection report')
    print('dual reference',tested,distinct,peak)
    print('active',report['active']['base']['count'],report['active']['trial']['count'],
          'added',report['active']['added'],'removed',report['active']['removed'])


if __name__=='__main__':
    main(sys.argv[1:])

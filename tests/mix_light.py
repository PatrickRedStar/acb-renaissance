"""Hold out two light directions for panels or all changed paired materials."""
import argparse
import json
import os
from pathlib import Path
import struct
import subprocess
import time
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent))
import mix_matrix as mm
import mix_release as release
from mix_matrix import m, mix, pack_lab

LIGHTS = {'reverse':(-.90,.30,.32), 'high':(.28,.64,.71)}


def run(folder, pack, rows, args, direction):
    files = m.read(pack/'pack.json')['files']
    pack_lab.prepare(args.gfx_hd, pack/'gfx_r01', folder, [':'.join(mm.key(r)) for r in rows],
                     args.inventory, mix=True, direction=direction)
    inputs = mm.check_inputs(folder, rows, files)
    m.wait_idle()
    with (folder/'run.log').open('xb') as log:
        proc = subprocess.run(['bash','run.sh','pack.exe'], cwd=folder, stdout=log,
                              stderr=subprocess.STDOUT)
    if proc.returncode:
        sys.exit(proc.returncode)
    m.check(inputs == mm.check_inputs(folder,rows,files), 'Readback input changed')
    probe = m.measurements(folder,rows,inputs)
    out = mix.validate(folder,[mm.key(r) for r in rows])
    return inputs, probe, out


def compare(rows, old, new):
    a, p, left = old
    b, q, right = new
    m.check(a['fixture_sha256']==b['fixture_sha256'] and a['exe_sha256']==b['exe_sha256']
            and a['mix']==b['mix'], 'Different binaries or shading within one comparison')
    m.check(p==q, 'Unexpected change in the full-resolution or far test')
    for x,y in zip(a['cases'],b['cases'],strict=True):
        for role in ('diffuse','normal'):
            m.check(x[role]['original_sha256']==y[role]['original_sha256']
                    and x[role]['overlay_sha256']!=y[role]['overlay_sha256'], 'Unexpected maps')
    comparisons = release.compare(left,right)
    result = dict(fixture=a['fixture_sha256'], probes_each=p['probes'], panels={})
    for i,r in enumerate(rows):
        values=comparisons[i*9:i*9+9]
        result['panels'][r['diffuse']] = values
    return result


def select_materials(batches, aa, bb):
    m.check(aa.keys()==bb.keys() and all((v['source'],v['bytes'])==
            (bb[k]['source'],bb[k]['bytes']) for k,v in aa.items()), 'Changed y9 source inventory')
    selected = [r for batch in batches for r in batch if any(
        aa[k+'.tex']['result']!=bb[k+'.tex']['result'] for k in mm.key(r))]
    m.check(selected, 'No changed materials')
    return [selected[i:i+15] for i in range(0,len(selected),15)]


def mip_changed(first, second):
    with first.open('rb') as a, second.open('rb') as b:
        header = a.read(20)
        m.check(len(header)==20 and header==b.read(20), 'Different HD01 headers')
        magic,w,h,fmt,levels = struct.unpack('<4sII4sI',header)
        m.check(magic==b'HD01' and 0<w<=8192 and 0<h<=8192 and levels>=2
                and fmt in (b'DXT1',b'DXT5'), 'Invalid HD01 input')
        size = ((w+3)//4)*((h+3)//4)*(8 if fmt==b'DXT1' else 16)
        changed = False
        while size:
            n = min(size,65536)
            x,y = a.read(n),b.read(n)
            m.check(len(x)==len(y)==n, 'Truncated mip zero')
            changed |= x!=y
            size -= n
        return changed


def image_control(old, new, both):
    # The left 512 pixels are the y9 image. A byte-identical mip zero
    # requires the same rendered right half, too.
    with old.open('rb') as a, new.open('rb') as b:
        m.check(a.read(16)==b.read(16)==b'P6\n1024 512\n255\n', 'Invalid preview')
        width = 3072 if both else 1536
        for _ in range(512):
            x,y = a.read(3072),b.read(3072)
            m.check(len(x)==len(y)==3072 and x[:width]==y[:width], 'Different reference pixels')
        m.check(not a.read(1) and not b.read(1), 'Extra preview data')


def compare_motion(first, second, changed, top):
    m.check(mix.checked(first)==mix.checked(second) and first['stats'][0]==second['stats'][0],
            'Different y9 motion')
    roles = top if first['path']=='near' else changed
    if not roles:
        m.check(first==second, 'Changed readback at unchanged mip zero')
    for bit,role in enumerate(('diffuse','normal'),1):
        if role not in roles:
            # The unchanged single-map variant also has identical spatial
            # coincidence counts with y9, irrespective of the other bits.
            def projection(row):
                return [sum(n for i,n in enumerate(row['bins']) if i&(1 | 1<<bit)==mask)
                        for mask in (0,1,1<<bit,1 | 1<<bit)]
            m.check(first['stats'][bit]==second['stats'][bit] and
                    projection(first)==projection(second), 'Unchanged isolated '+role+' moved')
    return dict(view=first['view'],path=first['path'],y9=first['stats'][0],
                previous=first['stats'][3],next=second['stats'][3])


def compare_materials(rows, old, new, folders):
    a,p,left = old
    b,q,right = new
    m.check(all(a[tag]==b[tag] for tag in ('fixture_sha256','exe_sha256','layer_sha256','mix')),
            'Different binaries or shading within one comparison')
    m.check(p['probes']==q['probes']==3072*len(rows) and len(left)==len(right)==9*len(rows),
            'Incomplete controls')
    panels,changes={},{}
    for i,(r,x,y,u,v) in enumerate(zip(rows,a['cases'],b['cases'],p['rows'],q['rows'],strict=True)):
        changed,top = [],[]
        for role,metric in [('diffuse','color_changed'),('normal','xy_changed')]:
            m.check(x[role]['original_sha256']==y[role]['original_sha256'], 'Different y9 map')
            if x[role]['overlay_sha256']!=y[role]['overlay_sha256']:
                changed.append(role)
                if mip_changed(*(f/'gfx_r01'/(r[role]+'.tex') for f in folders)):
                    top.append(role)
            if role not in top:
                m.check(u[metric]==v[metric], 'Unchanged top map differs')
        m.check(changed and (top or u==v), 'Redundant pair or changed near probes')
        key = r['diffuse']
        image_control(*(f/('pair-'+key+'.ppm') for f in folders),both=not top)
        changes[key]=dict(normal=r['normal'],changed=changed,mip0_changed=top)
        panels[key]=[compare_motion(left[j],right[j],changed,top) for j in range(9*i,9*i+9)]
    return panels,changes


def material_series(args, target, jobs):
    result={}
    for name,direction in LIGHTS.items():
        light=result[name]=dict(direction=direction,batches=[],panels={},changes={})
        for i,rows in enumerate(jobs,1):
            folders,observations,seconds=[],[],[]
            for version,pack in [('old',args.old),('new',args.new)]:
                folder = target/f'{name}-{version}-{i:02d}'
                start = time.monotonic()
                observation = run(folder,pack,rows,args,direction)
                seconds.append(round(time.monotonic()-start,3))
                folders.append(folder)
                observations.append(observation)
                proof = dict(schema=1,probes=observation[1]['probes'],rows=len(observation[2]),
                             inputs=m.sha(folder/'inputs.json'),shots=m.sha(folder/'pack-results.jsonl'),
                             motion=m.sha(folder/'mix.jsonl'))
                with (folder/'verified-mix.json').open('x') as out:
                    json.dump(proof,out,sort_keys=True,indent=2)
            panels,changes=compare_materials(rows,*observations,folders)
            light['panels'].update(panels)
            light['changes'].update(changes)
            light['batches'].append(dict(fixture=observations[0][0]['fixture_sha256'],
                probes_each=3072*len(rows),pairs=len(rows),old_seconds=seconds[0],new_seconds=seconds[1]))
            print(name, i, 'of',len(jobs), len(rows),'pairs with matching y9 controls',flush=True)
    for i in range(len(jobs)):
        m.check(len({v['batches'][i]['fixture'] for v in result.values()})==len(LIGHTS),
                'Light did not change')
    m.check(result['reverse']['changes']==result['high']['changes'],'Map selection changed')
    return result


def main(argv):
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ('old','new','gfx_hd','inventory','output'):
        cli.add_argument(name,type=Path)
    cli.add_argument('--materials',action='store_true',
                     help='Compare all changed pairs, including mip zero and single-map changes')
    args = cli.parse_args(argv)
    m.check(os.getenv('ACB_MATRIX_GUARD')=='active', 'Use tools/pack_guard.py matrix light')
    target = args.output.resolve()
    m.check(not os.path.lexists(args.output) and
            not any((d/'.git').exists() or (d/'ACBSP.exe').exists() for d in (target,*target.parents))
            and not any(target.is_relative_to(p.resolve()) for p in (args.old,args.new,args.gfx_hd,pack_lab.ROOT)),
            'Use a fresh private destination')
    aa,bb=[m.read(p/'pack.json')['files'] for p in (args.old,args.new)]
    batches=list(m.batches(args.old))
    m.check(batches==list(m.batches(args.new)), 'Different pair order')
    if args.materials:
        jobs=select_materials(batches,aa,bb)
        target.mkdir(mode=0o700,parents=True)
        result=material_series(args,target,jobs)
    else:
        rows=[r for group in batches for r in group if any(aa[k+'.tex']!=bb[k+'.tex'] for k in mm.key(r))]
        m.check(len(rows)==2 and all(r['kind']=='contour' for r in rows), 'Expected two new panels')
        for pair in rows:
            for k in mm.key(pair):
                mm.full_level_equal(args.old/'gfx_r01'/(k+'.tex'), args.new/'gfx_r01'/(k+'.tex'))
        target.mkdir(mode=0o700,parents=True)
        result={}
        for name, direction in LIGHTS.items():
            old, new = (run(target/(name+'-'+version),pack,rows,args,direction)
                        for version, pack in (('old',args.old),('new',args.new)))
            result[name]=dict(direction=direction,**compare(rows,old,new))
            print(name, 'matching controls and near samples',flush=True)
        m.check(len({v['fixture'] for v in result.values()})==len(LIGHTS), 'Light did not change')
    with (target/'light.json').open('x') as out:
        json.dump(result,out,indent=2,allow_nan=False)
        out.write('\n')

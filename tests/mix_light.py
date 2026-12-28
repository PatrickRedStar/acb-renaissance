"""Hold out two light directions after choosing the panel filter."""
import argparse
import json
import os
from pathlib import Path
import subprocess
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


def main(argv):
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ('old','new','gfx_hd','inventory','output'):
        cli.add_argument(name,type=Path)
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

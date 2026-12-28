"""Recheck the difficult implicit LOD transitions with unchanged trajectories."""
import argparse
from itertools import product
import json
import os
from pathlib import Path
import subprocess
import sys
HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import zinc_lab as z
from zinc_lab import m,mix,fit,pack_lab
from metal_lab import PROJECTIONS,LIGHTS

FILES={**z.FILES,'mix_motion.h':'zinc_replay.h','metal_motion.h':'metal_motion.h'}


def compare(old,records):
    before=[r for r in old['sweeps'] if r['path']=='transition']
    m.check(len(before)==len(records)==12,'Missing transition')
    out=[]
    for a,b,(view,light) in zip(before,records,product(range(4),range(3))):
        m.check((b['projection'],b['light'],b['path'])==(view,light,2) and
                (a['projection'],a['light'])==(PROJECTIONS[view],LIGHTS[light]),'Different trajectories')
        m.check(a['stats'][:2]==b['stats'][:2] and a['changed'][:2]==b['changed'][:2],
                'Different base or colour control')
        mix.checked(dict(view='motion',path='mip',diffuse=z.PAIR[0],normal=z.PAIR[1],
                         samples=mix.SAMPLES,repeat_changed=0,stats=b['stats'],bins=b['bins']))
        out.append(dict(projection=a['projection'],light=a['light'],base=a['stats'][0],
                        initial=a['stats'][3],filtered=b['stats'][3]))
    return out


def main(argv):
    arg=argparse.ArgumentParser(description=__doc__)
    for name in ('layer','inventory','candidate','output'):
        arg.add_argument(name,type=Path)
    opt=arg.add_mutually_exclusive_group(required=True)
    opt.add_argument('--run',action='store_true')
    opt.add_argument('--verify',action='store_true')
    a=arg.parse_args(argv)
    m.check(not a.run or os.getenv('ACB_MATRIX_GUARD')=='active','Use tools/pack_guard.py matrix zinc-replay')
    root=a.output.resolve()
    m.check(not a.output.is_symlink() and not any(root.is_relative_to(p) for p in
            (HERE.parent,a.layer.resolve(),a.candidate.resolve(),a.inventory.resolve().parent))
            and not any((d/'.git').exists() or (d/'ACBSP.exe').exists() or (d/'ACRSP.exe').exists()
                        for d in (root,*root.parents)), 'Use a separate private folder')
    pack,base,rows,manifest=fit.source(a.layer.resolve())
    alt,proof=fit.validate(pack,base,rows,manifest,a.candidate,a.inventory)
    meta=a.candidate/'zinc-fit-01.json'
    m.check(proof==m.read(meta),'Different rebuild')
    control=HERE.parent/'docs/metal-01.json'
    old=m.read(control)
    header=pack_lab.shader(HERE,'ps',(HERE/'metal.hlsl').read_text(),dual=True).replace('ps_code','metal_code')
    if a.run:
        root.parent.mkdir(parents=True,exist_ok=True)
        z.prepare(base,a.candidate/'gfx_r01',pack/'gfx_r01'/fit.N,root,a.inventory,header,FILES)
    doc=z.inputs(root,rows,alt,manifest[fit.N]['result'],header,FILES)
    if a.run:
        m.wait_idle()
        with (root/'run.log').open('xb') as log:
            rc=subprocess.run(['bash','run.sh','pack.exe'],cwd=root,stdout=log,stderr=subprocess.STDOUT).returncode
        if rc:
            sys.exit(rc)
        m.check(doc==z.inputs(root,rows,alt,manifest[fit.N]['result'],header,FILES),'Changed inputs')
    check=m.measurements(root,rows,doc)
    m.check(f"dual reference={old['point_checks']} distinct={old['distinct_normal_reads']} peak={old['peak_channel_error']}"
            in (root/'run.log').read_text().splitlines(),'Different reference')
    results=compare(old,mix.read(root,'transitions.jsonl'))
    totals={}
    for k in ('base','initial','filtered'):
        counts,energy,peaks=zip(*(r[k] for r in results))
        totals[k]=[sum(counts),sum(energy),max(peaks)]
    report=dict(schema=1,lab_only=True,release_pairs_added=0,control=m.sha(control),fit=m.sha(meta),
                fixture=m.sha(HERE/'metal_motion.h'),shader=m.sha(HERE/'metal.hlsl'),
                program=doc['exe_sha256'],probes=check['probes'],sweeps=results,summary=totals,
                samples=len(results)*mix.SAMPLES)
    target=root/'zinc-replay-01.json'
    if a.run:
        with target.open('x') as out:
            json.dump(report,out,indent=2)
            out.write('\n')
    else:
        m.check(not target.is_symlink() and m.read(target)==report,'Different replay')
    print(totals)


if __name__=='__main__':
    main(sys.argv[1:])

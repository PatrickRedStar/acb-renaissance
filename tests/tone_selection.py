"""Choose a fixed BC color treatment on three calibration views, before relighting.

Provide the previous batch.json, its four-way reference and four experiment
folders in order: scoped, full chain for near, firm scoped, firm full for near.
Each experiment contains lab/mix-*/ and maps/ from the guarded variant run.
"""
import argparse
import json
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
sys.path.insert(0,str(HERE.parent/'tools'))
import mix_matrix as matrix
import mix_judge as judge
from select_mips import token

m = matrix.m
mix = matrix.mix


def read(folder):
    cases, rows = {}, []
    for part in sorted(folder.glob('mix-*')):
        proof, inputs = m.read(part/'verified-mix.json'), m.read(part/'inputs.json')
        for field, name in [('motion','mix.jsonl'),('inputs','inputs.json'),('shots','pack-results.jsonl')]:
            m.check(proof[field] == m.sha(part/name), 'Changed measurements')
        m.check(proof['rows']==9*len(inputs['cases']) and proof['probes']==3072*len(inputs['cases'])
                and inputs['exe_sha256']==m.sha(part/'pack.exe')
                and inputs['layer_sha256']==m.sha(part/'overlay_layer.h')
                and inputs['mix'] == {n:m.sha(HERE/n) for n in
                                 ('pack_gpu.c','motion_metric.h','mix_motion.h','pack_lab.py')}
                and inputs['fixture_sha256']==m.sha(part/'fixture.h'), 'Wrong fixture')
        keys = []
        for case in inputs['cases']:
            c,n = (case[k]['key'] for k in ('diffuse','normal'))
            m.check(c not in cases, 'Duplicate pair')
            cases[c] = case
            keys.append((c,n))
        rows.extend(mix.validate(part,keys))
    return cases,rows


def eligible(item):
    views = item['views']
    m.check(set(views)==set(mix.VIEWS) and all(set(v['paths'])==set(mix.PATHS)
            for v in views.values()), 'Incomplete calibration')
    cells = [p for v in views.values() for p in v['paths'].values()]
    return all(max(cell['vs_previous'])<=0 for cell in cells) and any(
        cell['vs_previous'][0]<0 for cell in cells)


def scope(item,extend):
    paths = [p for p in mix.PATHS if all(v['paths'][p]['previous'][0]>v['paths'][p]['y9'][0]
                                       for v in item['views'].values())]
    m.check(paths and (not extend or paths==['near']), 'Not a targeted regression')
    return 'all' if extend or ('near' in paths and len(paths)>1) else 'near' if 'near' in paths else 'mips'


def run(batch,base,experiments):
    previous,originals = read(base)
    jobs = {i['diffuse']:i for i in m.read(batch)['items'] if i['status']=='encoded'}
    selected,counts = {},[]
    for idx,folder in enumerate(experiments):
        cases,rows = read(folder/'lab')
        report = judge.compare(originals,rows,preserve_near=False)
        passed = 0
        for item in report['items']:
            c,n = item['diffuse'],item['normal']
            before,after,job = previous[c],cases[c],jobs[c]
            m.check(job['normal']==n and job['kind']!='contour' and before['normal']==after['normal']
                    and before['diffuse']['overlay_sha256']!=after['diffuse']['overlay_sha256'],
                    'Changed normal, panel or redundant variant')
            for role,key in [('diffuse',c),('normal',n)]:
                file = job['files'][key+'.tex']
                m.check(file['source']==before[role]['original_sha256']==after[role]['original_sha256']
                        and file['result']==before[role]['overlay_sha256']
                        and m.sha(folder/'maps'/(key+'.tex'))==after[role]['overlay_sha256'],
                        'Source or result mismatch')
            mode = ('firm-' if idx>=2 else '')+'tone-'+scope(item,idx%2)
            if before['tail']==after['tail'] and eligible(item):
                passed += 1
                sig = token(c,n,job['kind'],*(job['files'][k+'.tex']['source'] for k in (c,n)))
                selected.setdefault(c,dict(diffuse=c,normal=n,kind=job['kind'],signature=sig,
                    mode=mode,result=after['diffuse']['overlay_sha256'],total=item['total']))
        counts.append(dict(test=idx+1,compared=len(cases),eligible=passed,retained=len(selected)))
    result = [selected[c] for c in sorted(selected)]
    m.check(result,'No eligible variants')
    return dict(schema=1,calibrated=list(mix.VIEWS),metrics=list(judge.METRICS),
                trials=counts,total=judge.combine([i['total'] for i in result]),items=result)


if __name__=='__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('batch',type=Path)
    cli.add_argument('reference',type=Path)
    cli.add_argument('runs',type=Path,nargs=4)
    args = cli.parse_args()
    print(json.dumps(run(args.batch,args.reference,args.runs),indent=2))

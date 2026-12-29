#!/usr/bin/env python3
"""Check all colour mip levels and collect independent architecture test metrics."""
import argparse
from collections import Counter
import json
from pathlib import Path
import sys
HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE),str(HERE.parent/'tools')]
import matrix_summary
import motion_summary
from material_bundle import read, require, sha
from check_material_pack import layout, decode

def alpha(path,expected):
    require(sha(path)==expected,'Map changed')
    count=pixels=0
    with path.open('rb') as src:
        tag,levels=layout(src.read(20))
        require(tag=='DXT1' and levels[-1][:2]==(1,1),'Expected complete DXT1 pyramid')
        for w,h,size in levels:
            data=src.read(size)
            require(len(data)==size,'Short level')
            c=decode(data,max(w,4),max(h,4),1)[:h,:w,3]
            count+=int((c<255).sum())
            pixels+=int(c.size)
        require(not src.read(1),'Trailing bytes')
    return len(levels),pixels,count

def review(folder):
    trial=folder/'trial'
    matrix=folder/'matrix'
    manifest=read(trial/'pack.json')
    require(manifest.get('lab_only') is True,'Not a lab fixture')
    gpu=matrix_summary.summary(trial,matrix)
    require(gpu==read(folder/'stats.json'),'Different GPU summary')
    bins=Counter()
    for part in sorted(matrix.glob('batch-*')):
        for case in read(part/'inputs.json')['cases']:
            name=case['diffuse']['key']+'.tex'
            counts=[alpha(part/d/name,manifest['files'][name][k]) for d,k in
                    (('gfx_hd','source'),('gfx_r01','result'))]
            require(counts[0]==counts[1],'Different alpha coverage')
            bins.update(dict(levels=counts[0][0],pixels=counts[0][1],not_opaque=counts[0][2],
                             pairs=1,opaque_pairs=int(not counts[0][2])))
    require(bins['pairs']==gpu['total']['pairs'],'Missing inputs')
    events=read(folder/'motion.json')
    require(events==motion_summary.summary(trial,matrix),'Different motion summary')
    return dict(lab_only=True,shader_confirmed=False,colour=dict(bins),gpu=gpu,
                motion={k:{'control':p['base']['count'],'candidate':p['trial']['count'],
                           'repeat_changed':p['repeat_changed']} for k,p in events['paths'].items()})

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path)
    print(json.dumps(review(p.parse_args().folder),indent=2,allow_nan=False))

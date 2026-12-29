"""Recheck recorded, HD-tagged s0/s1 calls. No attribution to visible pixels."""
import argparse
from collections import Counter
import json
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from material_queue import read_snapshot
from material_bundle import read,require,sha
from atlas_rules import atlas_queue,PAIRS,MANIFEST


def inspect(archive,queue):
    selection=atlas_queue(read(queue),MANIFEST,sha(queue))
    lookup={(int(n,16),int(d,16)):(d,True) for d,(n,_) in PAIRS.items()}
    lookup.update({(a,b):(d,False) for (b,a),(d,_) in list(lookup.items())})
    seen=set()
    counts=Counter()
    frames=Counter()
    missing=0
    for p in sorted(archive.glob('*.draws.gz')):
        require(p.is_file() and not p.is_symlink(),'Unexpected drawlist path')
        sample=Counter()
        def visit(d,ps,vs,kind):
            sample[d,ps,vs,kind]+=1
        identity,stats,lost=read_snapshot(p,lookup,visit)
        if identity in seen:
            continue
        require(not any(stats[key,'reversed_calls'] for key in PAIRS),'Unexpected slot order')
        seen.add(identity)
        missing+=lost
        counts.update(sample)
        frames.update({d for d,_,_,_ in sample})
    report=dict(snapshots=len(seen),unrecorded=missing,shader_confirmed=False,pairs={})
    for row in selection['items']:
        d=row['diffuse']
        pairs=Counter()
        triangles=0
        for (k,ps,vs,kind),n in counts.items():
            if k!=d:
                continue
            pairs[f'{ps:08x}/{vs:08x}']+=n
            if kind==0x402:
                triangles+=n
        require(sum(pairs.values())==row['calls'] and frames[d]==row['frames'],'Different draw archive')
        report['pairs'][d]=dict(frames=frames[d],calls=row['calls'],indexed_triangles_calls=triangles,
                                ps_vs_calls=dict(pairs.most_common()))
    return report


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('archive',type=Path)
    p.add_argument('queue',type=Path)
    args=p.parse_args()
    print(json.dumps(inspect(args.archive,args.queue),indent=2))

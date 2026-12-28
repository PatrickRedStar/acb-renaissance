"""Locate persistent motion events using the actual approved BC images.

The four-way experiments may live in multiple directories. Link them by
BOTH original and BOTH post-compression digests. Cross-check two views
against the release matrix before reading the experimental third view.
"""
import argparse
from collections import Counter
import json
from pathlib import Path
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent))
import tone_selection as sel
from mix_matrix import m, mix, catalog


def signature(row,sha):
    return tuple((row[k],*sha(k)) for k in ('diffuse','normal'))


def combined(experiments):
    cache={}
    for folder in experiments:
        cases,rows=sel.read(folder)
        for c,case in cases.items():
            row={role:case[role]['key'] for role in ('diffuse','normal')}
            key=signature(row,lambda role:(case[role]['original_sha256'],case[role]['overlay_sha256']))
            series=[r for r in rows if r['diffuse']==c]
            m.check(cache.setdefault(key,series)==series,'Inconsistent repeats of one image pair')
    return cache


def verify(series,controls):
    m.check(len(series)==9,'Missing third view')
    test={}
    for row in series:
        key=mix.checked(row)
        if key[1]=='test':
            test[key[2]]=row
            continue
        base=controls[key]
        bins=row['bins']
        m.check(base['base']==row['stats'][0] and base['trial']==row['stats'][3]
                and sum(bins[8::2])==base['added'] and sum(bins[1:8:2])==base['removed'],
                'Release matrix differs from the color study')
    m.check(set(test)==set(mix.PATHS),'Incomplete third view')
    return test


def review(package,matrix,experiments):
    cache=combined(experiments)
    targets,owners,manifest=catalog(package,matrix)
    items=[]
    for row in targets:
        def digests(role):
            entry=manifest[row[role]+'.tex']
            return entry['source'],entry['result']
        key=signature(row,digests)
        m.check(key in cache,'No measured third view for '+row['diffuse'])
        controls=mix.old_batch(owners[row['diffuse'],row['normal']])
        test=verify(cache[key],controls)
        delta={p:[v[0]-test[p]['stats'][0][0] for v in test[p]['stats'][1:]] for p in row['paths']}
        items.append(dict(**row,confirmed=[p for p in row['paths'] if delta[p][-1]>0],delta=delta))
    confirmed=[i for i in items if i['confirmed']]
    return dict(schema=1,calibrated=list(mix.VIEWS),two_views=len(items),three_views=len(confirmed),
                paths=dict(Counter(k for i in confirmed for k in i['confirmed'])),
                observed=sum(i['frames']>0 for i in confirmed),items=items)


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('bundle',type=Path)
    cli.add_argument('matrix',type=Path)
    cli.add_argument('experiments',type=Path,nargs='+')
    args=cli.parse_args()
    print(json.dumps(review(args.bundle,args.matrix,args.experiments),indent=2))

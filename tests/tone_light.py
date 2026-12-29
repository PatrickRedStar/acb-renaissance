"""Summarize a diffuse-only mix_light --materials report without disclosing paths.

Each trial is one material, light, view and path. Counts and amplitude sums
add across trials. Peak is the maximum. Lower values are called better.
This checks the supplied measurements, not the underlying texture bytes.
"""
import argparse
from itertools import product
import json
import math
from pathlib import Path
import re
import sys

sys.path.insert(0,str(Path(__file__).resolve().parent))
import mix_summary as mix
from mix_light import LIGHTS

METRICS = ('count','sum','peak')
VERSIONS = ('y9','previous','next')
GRID = tuple(product(mix.VIEWS,mix.PATHS))
check = mix.check


def fields(obj, names):
    check(type(obj) is dict and obj.keys()==set(names), 'Unexpected or missing fields')


def validate(doc, expected=None):
    fields(doc,LIGHTS)
    changes=doc['reverse']['changes']
    check(type(changes) is dict and changes and (expected is None or len(changes)==expected),
          'Incorrect pair count')
    seen=set()
    for key,item in changes.items():
        fields(item,('normal','changed','mip0_changed'))
        pair=mix.pair_key((key,item['normal']))
        check(not seen.intersection(pair),'Duplicate map')
        seen.update(pair)
        check(item['changed']==['diffuse'] and item['mip0_changed'] in ([],['diffuse']),
              'Expected diffuse-only edits')
    fixtures=set()
    for light,direction in LIGHTS.items():
        part=doc[light]
        fields(part,('direction','batches','panels','changes'))
        check(part['direction']==list(direction) and part['changes']==changes,'Different controls')
        fields(part['panels'],changes)
        batches=part['batches']
        check(type(batches) is list and len(batches)==(len(changes)+14)//15,'Incomplete batches')
        for i,b in enumerate(batches):
            fields(b,('pairs','fixture','probes_each','old_seconds','new_seconds'))
            n=min(15,len(changes)-i*15)
            check(mix.integer(b['pairs'],15)==n and mix.integer(b['probes_each'],3072*n)==3072*n,
                  'Incorrect number of probes')
            h=b['fixture']
            check(type(h) is str and re.fullmatch('[a-f0-9]{64}',h) and h not in fixtures,
                  'Missing or repeated fixture')
            fixtures.add(h)
            for tag in ('old_seconds','new_seconds'):
                t=b[tag]
                check(type(t) in (float,int) and math.isfinite(t) and t>=0,'Invalid run duration')
        for key,rows in part['panels'].items():
            check(type(rows) is list and len(rows)==len(GRID),'Incomplete readback')
            for row,cell in zip(rows,GRID):
                fields(row,('view','path',*VERSIONS))
                check((row['view'],row['path'])==cell,'Missing or reordered trial')
                for version in VERSIONS:
                    mix.distribution(row[version])
                if row['path']=='near' and not changes[key]['mip0_changed']:
                    check(row['previous']==row['next'],'Unchanged mip zero has different near results')
    return changes


def totals(rows):
    out={}
    for version in VERSIONS:
        count,total,peak=zip(*(r[version] for r in rows))
        out[version]=[sum(count),sum(total),max(peak)]
    return out


def tally(rows):
    result={}
    for i,metric in enumerate(METRICS):
        d=[r['next'][i]-r['previous'][i] for r in rows]
        result[metric]=dict(better=sum(x<0 for x in d),equal=d.count(0),worse=sum(x>0 for x in d))
    return result


def summarize(doc,expected=None):
    changes=validate(doc,expected)
    keys=sorted(changes)
    def group(selected,lights):
        sets=[[row for name in lights for row in doc[name]['panels'][key]] for key in selected]
        rows=[r for series in sets for r in series]
        return dict(pairs=len(sets),trials=len(rows),samples=len(rows)*mix.SAMPLES,
                    **(totals(rows) if rows else dict.fromkeys(VERSIONS)),
                    trials_vs_previous=tally(rows),pairs_vs_previous=tally([totals(s) for s in sets]))
    def split(lights):
        return dict(total=group(keys,lights),**{
            label:group([k for k in keys if bool(changes[k]['mip0_changed'])==top],lights)
            for label,top in [('mip0_changed',True),('mip0_unchanged',False)]})
    return dict(schema=1,metrics=METRICS,mip0_unchanged=sum(not c['mip0_changed'] for c in changes.values()),
                combined=split(LIGHTS),directions={name:split([name]) for name in LIGHTS},
                keys={k:dict(normal=changes[k]['normal'],mip0_changed=bool(changes[k]['mip0_changed']),
                             **group([k],LIGHTS)) for k in keys})


def read(path):
    check(path.is_file() and not path.is_symlink() and path.stat().st_size<=16*1024**2,'Unsafe input')
    return json.loads(path.read_bytes(),object_pairs_hook=mix.unique)


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('report',type=Path)
    cli.add_argument('--expect-pairs',type=int)
    args=cli.parse_args()
    try:
        result=summarize(read(args.report),args.expect_pairs)
    except (ValueError,TypeError,KeyError,OSError,RecursionError,OverflowError):
        cli.error('Invalid or incomplete diffuse-only light report')
    print(json.dumps(result,indent=2,allow_nan=False))

"""Recheck all lab folders and print only aggregate material metrics."""
import sys
import argparse
import json
from pathlib import Path
import statistics
import collections

sys.path.insert(0,str(Path(__file__).resolve().parent))
import pack_matrix as m

def summary(bundle,root):
    manifest=m.read(bundle/'pack.json')['files']
    reports=[]
    dimensions=collections.Counter()
    for i,group in enumerate(m.batches(bundle),1):
        lab=root/('batch-%02d'%i)
        doc=m.verify_inputs(lab,group,manifest)
        r=m.measurements(lab,group,doc)
        m.check(r==m.read(lab/'verified.json'),'Lab output changed')
        for c in doc['cases']:
            d,n=c['diffuse'],c['normal']
            t='same_grid'
            if d['width']==512 and d['height'] in (128,256):
                t=f"strip_512x{d['height']}_{m.pack_lab.SIDE//d['height']}x"
            elif d['height']==128:t='strip'
            elif d['width']>n['width']:t='larger_diffuse'
            elif d['width']<n['width']:t='larger_normal'
            dimensions[t]+=1
        reports.append(r)
    rows=[row for r in reports for row in r['rows']]
    def totals(rows):
        values=[r['lit_rgb_mae'] for r in rows]
        return dict(pairs=len(values),observed=sum(r['observed'] for r in rows),
                    lit_rgb_mae_min=min(values),lit_rgb_mae_median=statistics.median(values),
                    lit_rgb_mae_max=max(values),lit_pixels_changed=sum(r['lit_changed'] for r in rows),
                    pixels=len(values)*512**2)
    kinds=sorted({r['kind'] for r in rows})
    return dict(schema=1,scene='D3D9 fixed plane',batches=len(reports),
                probes=sum(r['probes'] for r in reports),
                fixed_BGRA=[sum(r['fixed_BGRA'][k] for r in reports) for k in range(4)],
                dimensions=dict(dimensions),total=totals(rows),
                alpha_changed=sum(r['alpha_changed'] for r in rows),
                far_changed=sum(r['far_changed'] for r in rows),
                repeat_changed=sum(r['repeat_changed'] for r in rows),
                categories={k:totals([r for r in rows if r['kind']==k]) for k in kinds})

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('bundle',type=Path)
    cli.add_argument('root',type=Path)
    args=cli.parse_args()
    print(json.dumps(summary(args.bundle,args.root),indent=2))

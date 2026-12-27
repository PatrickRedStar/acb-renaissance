"""Choose stronger reduced-level filtering only on matched, non-regressing pairs."""
import argparse
import hashlib
import json
from pathlib import Path
import sys

def token(diffuse,normal,kind,source_c,source_n):
    return hashlib.sha256(f'{diffuse}:{normal}:{kind}:{source_c}:{source_n}'.encode('ascii')).hexdigest()

def select(a,b):
    if not a or set(a)!=set(b):
        raise ValueError('Different captures')
    selected={}
    for k in sorted(a):
        l,r=a[k],b[k]
        if any(l[f]!=r[f] for f in ('kind','normal','signature','seen')):
            raise ValueError('Wrong pair, layout or original')
        gain=False
        allow=True
        for path in ('near','mid','mip'):
            x,y=l['paths'][path],r['paths'][path]
            if x['base']!=y['base'] or x['repeat_changed'] or y['repeat_changed']:
                raise ValueError('Unstable control')
            old,new=x['trial'],y['trial']
            if path=='near' and old!=new:
                raise ValueError('Native surface changed')
            if new[0]>old[0] or new[1]>old[1]:allow=False
            if new[0]<old[0]:gain=True
        if gain and allow and l['kind']!='contour':
            c,n=l['signature']
            selected[k]=token(k,l['normal'],l['kind'],c[1],n[1])
    return selected

def main():
    sys.path.insert(0,str(Path(__file__).resolve().parent))
    import motion_view
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('base','base_matrix','candidate','candidate_matrix','output'):
        p.add_argument(name,type=Path)
    args=p.parse_args()
    a=motion_view.load(args.base,args.base_matrix)
    b=motion_view.load(args.candidate,args.candidate_matrix)
    chosen=select(a,b)
    with args.output.open('x') as out:
        json.dump(chosen,out,indent=2,sort_keys=True)
        out.write('\n')
    print(f'{len(chosen)} of {len(a)} eligible')

if __name__=='__main__':main()

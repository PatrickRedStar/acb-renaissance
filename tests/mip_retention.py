#!/usr/bin/env python3
"""Compare a previous pack and a candidate using the same decoded normal grids."""
import argparse
import hashlib
from pathlib import Path
import json
import re
import sys
import numpy as np

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from check_material_pack import layout,decode,FORMATS
from material_bundle import require,read

def energy(data):
    result=0.
    for axis in (0,1):
        diff=np.diff(data,axis=axis)
        result+=float(np.sum(diff*diff,dtype=np.float64))
    return result

def bands(data):
    """Neighbour differences before and after averaging 4 x 4 texels."""
    h,w,_=data.shape
    blocks=data.reshape(h//4,4,w//4,4,2).mean(axis=(1,3))
    return energy(data),energy(blocks)

def measure(src,dst,w,h,fmt):
    require(w%4==0 and h%4==0 and min(w,h)>=8,'Invalid comparison grid')
    def planes(buf):
        image=decode(buf,w,h,FORMATS[fmt][1])
        return image[:,:,[3 if fmt=='DXT5' else 0,1]].astype(np.float32)
    a,b=planes(src),planes(dst)
    before,macro_a=bands(a)
    after,macro_b=bands(b)
    return dict(pixels=h*w,before=before,after=after,macro_before=macro_a,macro_after=macro_b,
                absolute=float(np.abs(b-a).sum(dtype=np.float64)))

def content(root,filename,record):
    require(re.fullmatch(r'[0-9a-f]{8}\.tex',filename) and not (root/'gfx_r01').is_symlink(),'Invalid map key')
    p=root/'gfx_r01'/filename
    require(p.is_file() and not p.is_symlink() and p.stat().st_size==record['bytes']<=32<<20,'Invalid file')
    buf=p.read_bytes()
    require(hashlib.sha256(buf).hexdigest()==record['result'],'Map changed')
    return buf

def compare(base,trial):
    master=read(base/'pack.json')['files']
    pairs=read(base/'materials.json')['pairs']
    names={q[role]+'.tex':role for q in pairs for role in ('diffuse','normal')}
    items=read(trial/'batch.json')['items']
    require(all(r['status'] in {'encoded','deferred'} for r in items),'Unexpected item state')
    new={k:v for r in items if r['status']=='encoded' for k,v in r['files'].items()}
    require(len(names)==2*len(pairs)==2*sum(r['status']=='encoded' for r in items)
            and master.keys()==new.keys()==names.keys(),'Different material sets')
    rows=[]
    for name in sorted(names):
        require(master[name]['source']==new[name]['source'],'Different originals')
        a=content(base,name,master[name])
        b=content(trial,name,new[name])
        if a==b:continue
        require(names[name]=='normal' and a[:20]==b[:20],'Changed colour or header')
        fmt,sizes=layout(a[:20])
        offset=20
        for mip,(w,h,size) in enumerate(sizes):
            x,y=a[offset:offset+size],b[offset:offset+size]
            offset+=size
            if x==y:continue
            require(mip>0 and max(w,h)>128,'Changed native or distant level')
            rows.append(dict(normal=name[:-4],mip=mip,**measure(x,y,w,h,fmt)))
        require(offset==len(a)==len(b),'Mipmap length mismatch')
    return rows,len(pairs)

def summarize(rows,n):
    def group(part):
        def total(k):return sum(r[k] for r in part)
        def ratio(k):
            a=total(k+'before')
            return round((total(k+'after')/a)**.5,6) if a else None
        return dict(levels=len(part),pixels=total('pixels'),
                    xy_mae=round(total('absolute')/(2*total('pixels')),6) if part else 0.,
                    neighbour_rms_ratio=ratio(''),block_rms_ratio=ratio('macro_'))
    return dict(pairs=n,identical_colour=n,identical_native_normals=n,changed_normals=len({r['normal'] for r in rows}),
                changed_levels=group(rows),by_mip={str(i):group([r for r in rows if r['mip']==i])
                                                 for i in sorted({r['mip'] for r in rows})})

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('base',type=Path)
    cli.add_argument('trial',type=Path)
    cli.add_argument('--rows',type=Path)
    args=cli.parse_args()
    rows,n=compare(args.base,args.trial)
    if args.rows:
        with args.rows.open('x') as out:json.dump(rows,out,allow_nan=False)
    print(json.dumps(summarize(rows,n),indent=2,allow_nan=False))

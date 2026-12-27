"""Read existing BC1/3 mip pairs to measure usable normals, alpha and slope agreement."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import subprocess
import numpy as np
from PIL import Image
import catalog


def levels(folder, key):
    if not re.fullmatch('[a-f0-9]{8}', key):
        raise ValueError('Invalid key')
    path = folder / (key + '.tex')
    if not path.is_file() or path.is_symlink():
        raise ValueError('Missing map')
    w, h, fmt, n, status = catalog.header(path, path.stat().st_size)
    if status != 'ok' or fmt not in ('DXT1', 'DXT5') or max(w,h)>8192:
        raise ValueError('Unsupported HD01 layout')
    offset, result = 20, {}
    for i in range(n):
        size = ((w+3)//4)*((h+3)//4)*(8 if fmt=='DXT1' else 16)
        if min(w,h)>=8 and 64<=max(w,h)<=256:
            result[w,h] = (path,fmt,offset,size,i)
        offset += size
        w,h = max(1,w//2),max(1,h//2)
    return result


def decode(info, wh):
    path,fmt,offset,size,_ = info
    with path.open('rb') as f:
        f.seek(offset)
        b = f.read(size)
        if len(b)!=size:
            raise ValueError('Short BC data')
    return np.asarray(Image.frombytes('RGBA',wh,b,'bcn',(1 if fmt=='DXT1' else 3,)))


def components(n, fmt):
    # Same layout as the local packer's unpack_n, not an RGB colour.
    if fmt not in ('DXT1','DXT5'):
        raise ValueError('Unknown normal format')
    return n[:,:,[3 if fmt=='DXT5' else 0,1]].astype(np.float32)/127.5-1


def measure(c,n):
    valid=(n**2).sum(axis=2)<=1.0001
    opaque=c[:,:,3]>=250
    y=(c[:,:,0]*.2126+c[:,:,1]*.7152+c[:,:,2]*.0722)
    visible=valid & opaque
    keep=visible[1:-1,1:-1] & visible[:-2,1:-1] & visible[2:,1:-1] & visible[1:-1,:-2] & visible[1:-1,2:]
    def f(x): return round(float(x),5)
    result={'invalid':f(1-valid.mean()), 'high_alpha':f(opaque.mean()),'samples':int(keep.sum()),
            'alpha_range':[int(c[:,:,3].min()),int(c[:,:,3].max())]}
    if keep.sum()<128:
        return dict(result,review='alpha' if not opaque.all() else 'insufficient')
    grad=np.stack([(y[1:-1,2:]-y[1:-1,:-2])*.5,(y[2:,1:-1]-y[:-2,1:-1])*.5],-1)[keep]
    slopes=n[1:-1,1:-1][keep].astype(np.float64)
    slopes-=slopes.mean(0)
    grad-=grad.mean(0)
    gs=np.sqrt((grad**2).mean(0))
    ns=np.sqrt((slopes**2).mean(0))
    corr=np.divide((slopes*grad).mean(0),gs*ns,out=np.zeros(2),where=(gs>1.) & (ns>.01))
    # Sign varies by material. Neither luma nor this statistic defines height.
    review=('alpha' if not opaque.all() else 'invalid_normals' if valid.mean()<.98 else
            'uncertain' if np.min(np.abs(corr))<.2 else 'aligned_signal')
    return dict(result,review=review,slope_rms=f(np.linalg.norm(ns)),
                gradient_rms=f(np.linalg.norm(gs)),correlation=list(map(f,corr)))


def sample(folder,p):
    d,n=levels(folder,p['diffuse']),levels(folder,p['normal'])
    both=set(d)&set(n)
    if not both: return {'review':'no_shared_mip'}
    wh=min(both,key=lambda a:(abs(max(a)-128),a))
    return dict(measure(decode(d[wh],wh),components(decode(n[wh],wh),n[wh][1])),
                wh=list(wh),mips=[d[wh][4],n[wh][4]],packing=n[wh][1])


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('gfx_hd',type=Path)
    cli.add_argument('pairs',type=Path)
    cli.add_argument('out',type=Path)
    a=cli.parse_args()
    if any(a.out.resolve().is_relative_to(root) for root in
           (Path(__file__).resolve().parents[1],a.gfx_hd.resolve())):
        cli.error('Choose a local output outside the pack and Git')
    pairs=json.loads(a.pairs.read_text())['pairs']
    rows={}
    for i,p in enumerate(pairs):
        if i%16==0 and subprocess.run(['pgrep','-ix',r'ACBSP\.exe|ACRSP\.exe|test\.exe|probe\.exe|strandtest\.exe'],
                                     stdout=subprocess.DEVNULL).returncode!=1:
            raise SystemExit(75)
        if p['diffuse'] in rows: raise ValueError('Repeated pair')
        rows[p['diffuse']]=sample(a.gfx_hd,p)
    summary=Counter(r['review'] for r in rows.values())
    with a.out.open('x') as out:
        json.dump({'summary':summary,'samples':rows},out,allow_nan=False)
    print(json.dumps(summary,sort_keys=True))


if __name__=='__main__':
    main()

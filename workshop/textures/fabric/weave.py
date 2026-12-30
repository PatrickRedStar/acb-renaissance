"""Plain weave tiles: flatten soft blotches, cut at the thread period that wraps best, cross-fade the edge. paint.png is the untouched painting.
Builds the maps itself with atlas=1: seamless() in redraw.py would add a visible step to an edge that already wraps. Do not use fan.py build for these keys."""
import sys;from pathlib import Path
sys.path[:0]=[str(Path(__file__).resolve().parents[1])]
import fan;from core import *
lock=fan.cpu();B=48
for k in sys.argv[1:]:
    d=D/k
    if not (d/'paint.png').exists():(d/'new.png').rename(d/'paint.png')
    a=np.asarray(Image.open(d/'paint.png').convert('RGB')).astype(float);p=80
    pad=np.pad(a,((p,p),(p,p),(0,0)),'reflect')
    a-=np.stack([R.blur(pad[...,c],25)[p:-p,p:-p]-a[...,c].mean() for c in range(3)],2)
    a=a[24:-24,24:-24]
    for ax in (0,1):
        a=np.moveaxis(a,ax,0);n=len(a);g=a.mean(2)
        e={(s,L):np.abs(g[s:s+B]-g[s+L:s+L+B]).mean() for L in range(int(n*.8),n-B) for s in range(0,n-L-B+1,8)}
        s,L=min(e,key=e.get);t=np.linspace(0,1,B)[:,None,None]
        o=a[s:s+L].copy();o[:B]=a[s+L:s+L+B]*(1-t)+a[s:s+B]*t
        print(k,ax,'start',s,'period',L,'misfit %.1f, random %.1f'%(e[s,L],np.median(list(e.values()))));a=np.moveaxis(o,0,ax)
    Image.fromarray(a.clip(0,255).round().astype(np.uint8)).save(d/'new.png')
    M[k]=(*M[k][:4],1,M[k][5])   # in memory only: spec.json keeps atlas 0 for tile3x3.jpg
lock.close();sys.exit(fan.make(sys.argv[1:]))

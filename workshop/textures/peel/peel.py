"""peel.py KEY...: evenly spread fine bumps of a normal map down to 1.2 of the game's (median outside edges); joints, chips and stone edges stay. Colour is not touched.
Always starts from the map as it was before (kept in src/), so it can be run again. Writes to accepted2/maps under a temporary name, then renames."""
import sys;from pathlib import Path
D=Path(__file__).resolve().parent;sys.path.insert(0,str(D))
from scan import *
import os,csv
from concurrent.futures import ProcessPoolExecutor
AIM=1.2;FLOOR=.05   # a game map that is almost flat gives no measure: there the bumps stop at a slope of about 3 degrees
B=((1,2),(2,4),(4,8),(8,16))
def smooth(x):x=x.clip(0,1);return x*x*(3-2*x)
def edges(o,n):
    """1 on joints, chips and stone edges: places where the relief is far stronger than usual, over a stretch and not on one bump. Ours counts only at the coarser step, where bumps do not reach"""
    m=0
    for q,a,b in((o,3,10),(o,6,20),(n,8,24)):
        e=np.sqrt(R.blur((band(q,a,b)**2).sum(0),b/2).clip(0));m=np.maximum(m,smooth((e/np.median(e)-1.7)/1.3))
    return R.blur(m,3).clip(0,1)
def work(k):
    g=G/f'{k}.tex';s=D/'src'/g.name;src=next((d/g.name for d in(F/'accepted2/maps',F/'accepted/maps') if (d/g.name).exists()),None)
    if not s.exists():s.write_bytes(src.read_bytes())
    o,n=xy(g),xy(s);m=edges(o,n);free=m<.2;med=lambda q:np.median(q[free]);so,sn=slope(o),slope(n);aim=max(AIM*med(so),FLOOR)
    W=[band(n,a,b)*(1-m) for a,b in B];first=[max(.001,min(1.,med(np.hypot(*band(o,a,b)))/med(np.hypot(*band(n,a,b))))) for a,b in B]   # finer steps that are not too strong stay
    make=lambda p:n-sum(w*(1-f**p) for w,f in zip(W,first));lo,hi=0.,4.
    for _ in range(7):
        p=(lo+hi)/2;lo,hi=(p,hi) if med(slope(make(p)))>aim else (lo,p)
    out=make(hi);gains=[round(float(f**hi),2) for f in first]
    out/=np.maximum(1,np.hypot(*out)/.92)
    b=g.read_bytes();dx=b[12:16]==b'DXT5';X,Y=(out+1)*127.5;u=np.full(X.shape,255.)
    q=F/'accepted2/maps'/(g.name+'.tmp');R.encode(T/'pack',q,'bc3n' if dx else 'bc1',R.mips(np.stack([u,Y,Y,X] if dx else [X,Y,u,u],2))[:struct.unpack('<4I',b[4:20])[3]])
    z=q.read_bytes();assert len(z)==len(b) and z[:20]==b[:20],k
    v=xy(q);sv=slope(v);rms=lambda x:float(np.sqrt((x**2).mean()));os.replace(q,q.with_suffix(''));e=m>.8;top=lambda c:float(np.hypot(*band(c,1,16))[e].mean()) if e.any() else 0
    return k,name[k],round(rms(sn)/rms(so),2),round(rms(sv)/rms(so),2),round(float(med(sn)/med(so)),2),round(float(med(sv)/med(so)),2),round(float(med(sn)),3),round(float(med(sv)),3),round(float(e.mean()),3),round(top(o),3),round(top(n),3),round(top(v),3),gains
if __name__=='__main__':
    (D/'src').mkdir(exist_ok=True)
    with ProcessPoolExecutor(1) as e:rows=list(e.map(work,sys.argv[1:]))
    h='key name rms_before rms_after bumps_before bumps_after slope_before slope_after edge_area edge_game edge_before edge_after gains'.split()
    print('\t'.join(h));[print('\t'.join(map(str,r))) for r in rows]
    old={r['key']:r for r in csv.DictReader((D/'peel.tsv').open(),delimiter='\t')} if (D/'peel.tsv').exists() else {}
    old.update({r[0]:dict(zip(h,r)) for r in rows})
    with (D/'peel.tsv').open('w') as f:w=csv.DictWriter(f,h,delimiter='\t');w.writeheader();w.writerows(old.values())

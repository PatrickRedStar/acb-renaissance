"""lit.py KEY...: game | before | after, colour lit from the side at 1:1"""
import sys;from pathlib import Path
D=Path(__file__).resolve().parent;sys.path.insert(0,str(D))
from scan import *
from PIL import ImageDraw
spec={v.get('normal'):k for f in F.glob('*/spec.json') for k,v in json.loads(f.read_text()).items()}
def colour(k):
    c=spec.get(k) or next((c for c,m in name.items() if m==name[k].replace('NormalMap','DiffuseMap')),None);ps=[d/f'{c}.tex' for d in(F/'accepted2/maps',F/'accepted/maps',G)] if c else []
    return next((p for p in ps if p.exists()),None)
def lit(m,c,z=400):
    h,w=m.shape[1:];y,x=h//4,w//4;m=m[:,y:y+z,x:x+z];n=np.dstack([m[0],-m[1],np.sqrt((1-(m**2).sum(0)).clip(0))]);L=np.array([.8,.35,.48]);s=(n@(L/np.linalg.norm(L))).clip(0)*1.5+.18
    base=np.full(s.shape+(3,),128.) if c is None else c[y:y+z,x:x+z];return Image.fromarray((base*s[...,None]).clip(0,255).astype(np.uint8))
if __name__=='__main__':
    ks=sys.argv[2:];S=Image.new('RGB',(3*404*2,404*((len(ks)+1)//2)))
    for i,k in enumerate(ks):
        p=colour(k);ms=[xy(q) for q in(G/f'{k}.tex',D/'src'/f'{k}.tex',F/'accepted2/maps'/f'{k}.tex')];c=R.read(p)[0][...,:3].astype(float) if p else None
        if c is not None and c.shape[:2]!=ms[1].shape[1:]:c=np.asarray(Image.fromarray(c.astype(np.uint8)).resize(ms[1].shape[:0:-1],3)).astype(float)
        for j,m in enumerate(ms):
            t=lit(m,c);ImageDraw.Draw(t).text((6,6),(k+' '+name[k][:-10] if j==0 else '')+(' GAME','BEFORE','AFTER')[j],fill=(255,255,0),stroke_width=2,stroke_fill=(0,0,0),font_size=17)
            S.paste(t,(i%2*1212+j*404,i//2*404))
    S.save(D/sys.argv[1],quality=90)

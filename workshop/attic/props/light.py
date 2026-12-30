"""Items through the game's own wall shader formula (PS 90aab900), beside game meshes. No cast shadows: the CPU picture is not a game frame."""
import sys,json;sys.path[:0]=['../../archives','.'];import numpy as np
from r import R,T,CUT
import r as _r;_T=_r.T
def T(k,s=256): return _T(k,s)
from extract import index,MESH,MAT,SET,TEX,ids,mesh,WORK
from PIL import Image,ImageDraw
key={v[0]:k for k,v in json.loads((WORK/'night/names.json').read_text()).items()};X=index('DataPC_ACR_Rome');import extract as _e;from pathlib import Path;_e.HERE=Path('.').resolve();Y=index('DataPC')
for _k in Y: X[_k]={**Y[_k],**X[_k]}
del Y
def pair(a):
    for s in ids(X[MAT].get(a,('',b''))[1],X[SET]):
        t=[X[TEX][q][0] for q in ids(X[SET][s][1],X[TEX])];d=[key.get(n) for n in t if 'Diffuse' in n];m=[key.get(n) for n in t if 'Normal' in n]
        if d and d[0]: return (m[0] if m else None,d[0])
def game(i):
    m=mesh(X[MESH][i][1]);o=[];print(X[MESH][i][0],'vertex colour mean',m['color'].mean(0).round(),'size',np.ptp(m['p'],0).round(2),[pair(a) for a in m['material'].tolist()])
    d=lambda q:(q[:,:3].astype(float)-127)/127
    for q,a in zip(m['sub'],m['material'].tolist()): o.append((m['p'],d(m['normal']),d(m['tangent']),m['color'][:,2::-1]/255.,m['uv'],np.full(len(m['p']),.9),m['faces'][q[2]:q[2]+q[3]],pair(a)))
    lo=np.concatenate([a[0][a[6].ravel()] for a in o]);c=(lo.min(0)+lo.max(0))/2;c[2]=lo[:,2].min();return [(a[0]-c,)+a[1:] for a in o]
def load(f,mats,n):
    b=open(f,'rb').read();o=0;r=[]
    for k in range(n):
        for far in(0,1):
            nv,nt,sol=np.frombuffer(b,'<i4',3,o);o+=12;V=np.frombuffer(b,np.dtype([('p','<f4',3),('n','u1',4),('t','u1',4),('c','u1',4),('uv','<i2',2),('ao','u1',4)]),nv,o);o+=32*nv;I=np.frombuffer(b,'<u2',3*nt,o).reshape(-1,3);o+=6*nt
            d=lambda q:(q[:,:3].astype(float)-127)/127;a=(V['p']/262136,d(V['n']),d(V['t']),V['c'][:,2::-1]/255.,V['uv']/32767*16,V['ao'][:,2]/255.);r.append([a+(I[:sol],mats[k][0]),a+(I[sol:],mats[k][1])] if sol<nt else [a+(I,mats[k][0])])
    return r
class S(R):
    sun=np.array([1.15,.95,.70]);amb=np.array([.95,.80,.74])      # side sky light fitted to the owner's frame: crate, sack and cloth agree within 15 %
    def draw(s,P,N,Tn,C,UV,AO,I,m,tone=.498):
        def smp(t,uv): return t[(uv[:,1]%1*t.shape[0]).astype(int)%t.shape[0],(uv[:,0]%1*t.shape[1]).astype(int)%t.shape[1]]
        nm=T(m[0]) if m and m[0] else None;al=T(m[1]) if m else None
        for i,w,Z,yy,xx in s.tris(P,I):
            uv=w@UV[i];n=w@N[i]
            if m and m[1]=='aa762694':
                g=smp(CUT,uv)[:,3]>=90/255.;w,Z,yy,xx,uv,n=w[g],Z[g],yy[g],xx[g],uv[g],n[g]
                if not len(Z): continue
            s.z[yy,xx]=Z;n/=np.linalg.norm(n,axis=1)[:,None]+1e-9
            if nm is not None:
                t=w@Tn[i];h=smp(nm,uv)[:,:2]*2-1;b=np.cross(n,t);n=t*h[:,:1]+b*h[:,1:2]+n*np.sqrt(np.maximum(0,1-(h**2).sum(1)))[:,None];n/=np.linalg.norm(n,axis=1)[:,None]+1e-9
            a=2*tone*(smp(al,uv) if al is not None else .5)*(w@C[i]);q=n*n;cube=s.amb*(q[:,:2].sum(1)[:,None]+q[:,2:]*np.where(n[:,2:]>0,1.3,.6))
            s.img[yy,xx]=np.clip(a*np.maximum(0,n@s.L)[:,None]*s.sun*s.lit+a*(w@AO[i])[:,None]*cube,0,1)
def quad(p,n,t,uv,m): return (np.array(p,float),np.tile(n,(4,1)).astype(float),np.tile(t,(4,1)).astype(float),np.ones((4,3)),np.array(uv,float),np.full(4,.85),np.array([[0,1,2],[0,2,3]]),m)
def view(items,lit,W=3000,H=860):
    s=S(W,H,(0,-6.2,1.35),(0,0,.42),2660,(-.55,-.62,.56));s.lit=lit
    s.draw(*quad([(-4,-3,0),(4,-3,0),(4,.5,0),(-4,.5,0)],(0,0,1),(1,0,0),[(0,3),(4,3),(4,1.2),(0,1.2)],(None,'55b92664')));s.draw(*quad([(-4,.5,0),(4,.5,0),(4,.5,4),(-4,.5,4)],(0,-1,0),(1,0,0),[(0,2),(4,2),(4,0),(0,0)],(None,'0ee03349')))
    for x,parts,tone in items:
        for a in parts: s.draw(a[0]+[x,0,0],*a[1:],tone=tone)
    return Image.fromarray((s.img*255).astype('u1')).resize((W//2,H//2),Image.BOX)

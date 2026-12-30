import sys,numpy as np;sys.path.insert(0,'.')
from dxt import tex
from PIL import Image
import os
G=(os.environ.get('ACB_GAME') or os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))+'/gfx_hd'
TT={}
def T(k,s=1024):
    if k not in TT:
        try: TT[k]=np.asarray(tex(f'{G}/{k}.tex',s).convert('RGB'))/255.
        except Exception as e: TT[k]=None
    return TT[k]
b=open('meshes.bin','rb').read();o=0;M=[]
for _ in range(20):
    nv,nt,sol=np.frombuffer(b,'<i4',3,o);o+=12
    V=np.frombuffer(b,np.dtype([('p','<f4',3),('n','u1',4),('t','u1',4),('c','u1',4),('uv','<i2',2),('ao','u1',4)]),nv,o);o+=32*nv
    I=np.frombuffer(b,'<u2',3*nt,o).reshape(-1,3);o+=6*nt;M.append((V,I,sol))
V_=('1bb4e1c3','aa762694')
W_,L_,C_,X_=('4e8ba9ea','22ed1b1d'),('1bb4e1c3','b702a80c'),('1bb4e1c3','570e5e63'),('0973bfdc','8480020e')
S_,D_,B_=('a2398d5f','d4c240b2'),('11c86c9c','75edb025'),('f7ea57be','401fef72')
MAT=[(W_,L_),(('59f46c5f','2ad49864'),D_),(('60ce713b','9fa29af2'),L_),(S_,L_),(('3c525312','5309fd24'),L_),(B_,L_),(('60ce713b','9fa29af2'),L_),(W_,L_),(X_,'glow'),(X_,C_),(C_,C_),(V_,V_)]
FAN=__import__('os').path.abspath(__file__+'/../../../..')+'/workshop/textures/ivy/maps'
IVY=os.environ.get('IVY',FAN);CUT=np.asarray(tex(f'{IVY}/aa762694.tex',1024).convert('RGBA'))/255.;TT['aa762694']=CUT[:,:,:3]
class R:
    def __init__(s,W,H,cam,at,F,sun,night=0,bg=(.55,.62,.70)):
        s.W,s.H,s.F=W,H,F;s.img=np.full((H,W,3),bg,float);s.z=np.full((H,W),1e9);s.cam=np.array(cam,float);f=np.array(at,float)-s.cam;s.f=f/np.linalg.norm(f);r=np.cross(s.f,[0,0,1]);s.r=r/np.linalg.norm(r);s.u=np.cross(s.r,s.f);s.L=np.array(sun)/np.linalg.norm(sun);s.night=night
    def tris(s,P,I):
        q=P-s.cam;z=q@s.f;S=np.stack([s.W/2+s.F*(q@s.r)/np.maximum(z,1e-6),s.H/2-s.F*(q@s.u)/np.maximum(z,1e-6)],1)
        for a,b_,c in I:
            if min(z[a],z[b_],z[c])<.15: continue
            A,B,D=S[a],S[b_],S[c];x0,y0=np.maximum(np.floor(np.minimum(np.minimum(A,B),D)),0).astype(int);x1,y1=np.minimum(np.ceil(np.maximum(np.maximum(A,B),D)),[s.W-1,s.H-1]).astype(int)
            if x1<x0 or y1<y0: continue
            d=(B[0]-A[0])*(D[1]-A[1])-(D[0]-A[0])*(B[1]-A[1])
            if abs(d)<1e-9: continue
            X,Y=np.meshgrid(np.arange(x0,x1+1)+.5,np.arange(y0,y1+1)+.5);w1=((X-A[0])*(D[1]-A[1])-(D[0]-A[0])*(Y-A[1]))/d;w2=((B[0]-A[0])*(Y-A[1])-(X-A[0])*(B[1]-A[1]))/d;k=(w1>=0)&(w2>=0)&(w1+w2<=1)
            if not k.any(): continue
            w=np.stack([(1-w1-w2)/z[a],w1/z[b_],w2/z[c]],-1)[k];Z=1/w.sum(1);yy=Y[k].astype(int);xx=X[k].astype(int);g=Z<s.z[yy,xx]
            if g.any(): yield [a,b_,c],(w*Z[:,None])[g],Z[g],yy[g],xx[g]
    def draw(s,P,N,Tn,C,UV,AO,I,m):
        def smp(t,uv): return t[(uv[:,1]%1*t.shape[0]).astype(int)%t.shape[0],(uv[:,0]%1*t.shape[1]).astype(int)%t.shape[1]]
        nm=None if m=='glow' or m[0] is None else T(m[0]);al=None if m=='glow' else T(m[1])
        for i,w,Z,yy,xx in s.tris(P,I):
            uv=w@UV[i]
            if m!='glow' and m[1]=='aa762694':
                g=CUT[(uv[:,1]%1*CUT.shape[0]).astype(int)%CUT.shape[0],(uv[:,0]%1*CUT.shape[1]).astype(int)%CUT.shape[1],3]>=90/255.;w,Z,yy,xx,uv=w[g],Z[g],yy[g],xx[g],uv[g]
                if not len(Z): continue
            s.z[yy,xx]=Z
            if m=='glow':
                q=np.stack([uv[:,0]%1-.5,uv[:,1]-.6],1);hot=np.clip(1-(q**2).sum(1)*3.2,0,1);s.img[yy,xx]=np.clip((w@C[i])*(.5+1.4*s.night)*(.55+.75*hot*hot)[:,None],0,1);continue
            n=w@N[i];n/=np.linalg.norm(n,axis=1)[:,None]
            if nm is not None:
                t=w@Tn[i];h=smp(nm,uv)[:,:2]*2-1;bb=np.cross(n,t);n=t*h[:,:1]+bb*h[:,1:2]+n*np.sqrt(np.maximum(0,1-(h**2).sum(1)))[:,None];n/=np.linalg.norm(n,axis=1)[:,None]
            k=1-.85*s.night;l=np.maximum(0,n@s.L)[:,None]*np.array([1.45,1.22,.95])*k+(.42+.18*n[:,2:])*(w@AO[i])[:,None]*np.array([.8,.9,1.1])*(1-.6*s.night)
            s.img[yy,xx]={'2ad49864':1.44,'9fa29af2':1.44,'5309fd24':1.44,'570e5e63':1.2}.get(m[1],1)*(smp(al,uv) if al is not None else np.full((len(uv),3),.45))*(w@C[i])*l
    def prop(s,kind,far,pos,c=1,sn=0):
        V,I,sol=M[2*kind+far];p=V['p']/262136;dec=lambda q:(q[:,:3].astype(float)-127)/127;Q=np.array([[c,-sn,0],[sn,c,0],[0,0,1]])
        a=(p@Q.T+pos,dec(V['n'])@Q.T,dec(V['t'])@Q.T,V['c'][:,2::-1]/255.,V['uv']/32767*16,V['ao'][:,2]/255.)
        if sol: s.draw(*a,I[:sol],MAT[kind][0])
        if sol<len(I): s.draw(*a,I[sol:],MAT[kind][1])
    def own(s,O,kind,pos,c,sn):
        M.append(O);k=len(M)-1;V,I,sol=O;p=V['p']/262136;dec=lambda q:(q[:,:3].astype(float)-127)/127;Q=np.array([[c,-sn,0],[sn,c,0],[0,0,1]])
        s.draw(p@Q.T+pos,dec(V['n'])@Q.T,dec(V['t'])@Q.T,V['c'][:,2::-1]/255.,V['uv']/32767*16,V['ao'][:,2]/255.,I,MAT[kind][1])
    def shadow(s,V):
        P=V['p']/262136+s.cam;uv=V['uv']/32767*16;al=V['c'][:,3]/255.
        for i,w,Z,yy,xx in s.tris(P,np.arange(len(P)).reshape(-1,3)):
            q=np.clip(1.35*(1-((w@uv[i])**2).sum(1)),0,1);s.img[yy,xx]*=(1-(w@al[i])*q*q)[:,None]
    def save(s,n): Image.fromarray((np.clip(s.img,0,1)**.8*255).astype('u1')).save(n)

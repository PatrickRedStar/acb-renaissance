"""Grass, bushes and a garden wall with a cap, like build12b_a0: how much each surface keeps under a shade layer."""
from corner2 import *
import pickle,os
def yard(W=1280):
    g=np.random.default_rng(3);t=[np.array([[(-40,-40,0),(40,-40,0),(40,40,0)],[(-40,-40,0),(40,40,0),(-40,40,0)]],float),box((-9,0,0),(9,.4,1.05)),box((-9,-.08,1.05),(9,.48,1.2))]
    n=26000;x=g.uniform(-5,5,n);y=g.uniform(-4.6,-1.3,n);h=g.uniform(.05,.16,n);a=g.uniform(0,6.3,n);w=.006;lean=g.normal(0,.35,(n,2))*h[:,None]
    B=np.stack([np.stack([x-np.cos(a)*w,y-np.sin(a)*w,0*x],-1),np.stack([x+np.cos(a)*w,y+np.sin(a)*w,0*x],-1),np.stack([x+lean[:,0],y+lean[:,1],h],-1)],1);t.append(B)
    m=5000;c=g.normal(0,1,(m,3));c/=np.linalg.norm(c,axis=1)[:,None];c=c*g.uniform(.6,1,m)[:,None]*np.array([1.4,.45,.5])+np.where(g.random(m)<.5,-3.,3.)[:,None]*np.array([1,0,0])+np.array([0,-.75,.42]);u,v=g.normal(0,.05,(2,m,3));t.append(np.stack([c-u,c+u,c+v*1.6],1))
    s=Scene(np.concatenate(t),(0,-6.2,1.75),(0,0,.75),(-.55,-.75,1.05),W);e=np.cumsum([len(q) for q in t]);s.kind=np.searchsorted(e,s.id,side='right');s.kind[s.sky]=-1;return s
def old12(s,day=1):k=kn(s,day);k[3]=(.95+(6.8-.95)*day,1.2+(7.65-1.2)*day,45,1/90);k[2]=(.3,1.8,.5*s.H/TY,.18*s.H);return k
L=lambda x:x@np.array([.3,.59,.11])
def marks(s):
    k=s.kind;X,Y,Z=s.world[...,0],s.world[...,1],s.world[...,2];w=(k==1)&(abs(s.n[...,1])>.9)&(abs(X)<1.4)
    return {'grass':((k==3)|((k==0)&(Y>-4.4)&(Y<-1.5)))&(abs(X)<4),'bushes':k==4,'wall 2-8 cm under cap':w&(Z<1.03)&(Z>.97),'wall 20-40 cm under cap':w&(Z<.85)&(Z>.65),'wall middle':w&(Z<.6)&(Z>.4),'wall foot 0-8 cm':w&(Z<.08),'cap front':(k==2)&(abs(s.n[...,1])>.9),'cap top':(k==2)&(s.n[...,2]>.9)}
if __name__=='__main__':
    s=yard(int(sys.argv[1]) if len(sys.argv)>1 else 1280);c=s.base();S12,J12=layer(Path(__file__).resolve().parent/'shade12');r=[]
    for S,J,k in((S12,J12,old12(s)),(SN,JN,kn(s))):x=ao(s,S,k,c);r.append(join(s,J,x,c));print('mean loss',round(float((L(c)-L(r[-1]))[~s.sky].mean()),3))
    for n,m in marks(s).items():print('%-26s n%7d kept %.2f > %.2f'%(n,m.sum(),(L(r[0][m])/L(c[m])).mean(),(L(r[1][m])/L(c[m])).mean()))
    show(np.concatenate([np.concatenate([c,r[0]],1),np.concatenate([r[1],c*0+np.minimum(L(r[1])/L(c),1)[...,None]],1)],0)).save('/tmp/acb-lab/light/grass.png')

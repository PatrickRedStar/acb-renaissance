"""capeq.py ВХОД.in [ВЫХОД.out ...] — качество плаща: сколько рёбер протыкает чужие треугольники, сколько ткани вывернуто наизнанку, размах и рывки. Первая строка — движение самой игры. Берутся кадры бега (скорость > 3 м/с)."""
import sys,struct,numpy as np
S='/tmp/acb-graphics-lab/'
def loadin(i):
    b=open(S+i,'rb').read(); nv,nt,fr,ne=struct.unpack_from('<4i',b); ix=np.frombuffer(b,'<u2',nt*3,16).reshape(-1,3).astype(int); ge=np.frombuffer(b,np.uint8,nv,16+nt*6); return ix,ge,np.frombuffer(b,'<f4',fr*nv*3,16+nt*6+nv+ne*2).reshape(fr,nv,3)
def loadout(o):
    q=open(S+o,'rb').read(); n,f,fr,_=struct.unpack_from('<4i',q); return np.frombuffer(q,'<u2',f*3,16).reshape(-1,3).astype(int),np.frombuffer(q,'<f4',fr*n*3,16+f*6).reshape(fr,n,3)
def weld(P,T): u,i=np.unique(P[len(P)//2].round(5),axis=0,return_inverse=True); i=i.ravel(); r=np.zeros(len(u),int); r[i]=np.arange(len(i)); return P[:,r],i[T]
def pierce(V,T,E):      # доля рёбер, которые протыкают чужой треугольник
    a,b=V[E[:,0]],V[E[:,1]]; d=b-a; p0,p1,p2=V[T[:,0]],V[T[:,1]],V[T[:,2]]; e1,e2=p1-p0,p2-p0; hit=np.zeros(len(E),bool); lo,hi=np.minimum(np.minimum(p0,p1),p2),np.maximum(np.maximum(p0,p1),p2)
    for s in range(0,len(E),256):
        A,D,B=a[s:s+256,None],d[s:s+256,None],b[s:s+256,None]; m=((np.minimum(A,B)<=hi)&(np.maximum(A,B)>=lo)).all(2); m&=~((E[s:s+256,0,None,None]==T)|(E[s:s+256,1,None,None]==T)).any(2); i,j=np.nonzero(m)
        if not len(i): continue
        q=np.cross(d[s+i],e2[j]); det=(e1[j]*q).sum(1); ok=np.abs(det)>1e-12; inv=1/np.where(ok,det,1); t=a[s+i]-p0[j]; u=(t*q).sum(1)*inv; r=np.cross(t,e1[j]); v=(d[s+i]*r).sum(1)*inv; w=(e2[j]*r).sum(1)*inv; g=ok&(u>0)&(v>0)&(u+v<1)&(w>0)&(w<1); hit[s+i[g]]=True
    return hit.mean()
def flip(V,T,sm):      # доля площади, чья нормаль смотрит против средней по окрестности
    n=np.cross(V[T[:,1]]-V[T[:,0]],V[T[:,2]]-V[T[:,0]]); N=sm@n; ar=np.linalg.norm(n,axis=1); return (ar*((n*N).sum(1)<0)).sum()/ar.sum()
def rate(P,T,ge,fr):
    P,T=weld(P,T) if ge is not None else (P,T); E=np.unique(np.sort(np.r_[T[:,[0,1]],T[:,[1,2]],T[:,[2,0]]],1),axis=0); nt=len(T); inc=np.zeros((nt,P.shape[1]),np.float32); inc[np.arange(nt)[:,None],T]=1; A=(inc@inc.T>0).astype(np.float32); sm=A.copy()
    for _ in range(3 if nt<600 else 6): sm=((sm@A)>0).astype(np.float32)
    F=[(pierce(P[k],T,E),flip(P[k],T,sm)) for k in fr]; F=np.array(F); a=np.diff(P[fr[0]:fr[-1]]-P[fr[0]:fr[-1]].mean(1,keepdims=True),2,axis=0)*3600; return 'протыкает %.1f%% рёбер (худший кадр %.1f%%), кадров с проколами %d%%, вывернуто %.1f%%, рывки %.0f/%.0f'%(100*F[:,0].mean(),100*F[:,0].max(),100*(F[:,0]>.002).mean(),100*F[:,1].mean(),*np.percentile(np.linalg.norm(a,axis=2),[50,99]))
if __name__=='__main__':
    T,ge,P=loadin(sys.argv[1]); c=P.mean(1); v=np.zeros(len(P)); v[6:-6]=np.linalg.norm((c[12:]-c[:-12])[:,:2]*5,axis=1); run=np.nonzero(v>float(3))[0]; run=run[run>100]; print(sys.argv[1],'кадров',len(P),'бег',len(run),'скорость до %.1f'%v.max())
    if len(run)<30: sys.exit()
    fr=run[::max(1,len(run)//50)]; print(' игра   ',rate(P,T,ge,fr))
    for o in sys.argv[2:]: t,X=loadout(o); print(' '+o,rate(X,t,None,fr))

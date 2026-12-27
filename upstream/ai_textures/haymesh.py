"""Разбор сетки стога gfx/hay.bin (её пишет LAB-модуль)"""
import numpy as np
def load(f='gfx/hay.bin'):
    b=open(f,'rb').read(); nv,n,mi=map(int,np.frombuffer(b,np.uint32,3)); v=np.frombuffer(b,np.uint8,nv*32,12).reshape(-1,32); x=np.frombuffer(b,np.uint16,n*3,12+nv*32).reshape(-1,3).astype(int)-mi
    P=np.frombuffer(v[:,:6].tobytes(),np.int16).reshape(-1,3)*(10/32767); N=v[:,8:11]-127.; N/=np.linalg.norm(N,axis=1)[:,None]; return P,N,np.frombuffer(v[:,20:24].tobytes(),np.int16).reshape(-1,2)/2047.94,x
if __name__=='__main__':
    P,N,uv,x=load(); a,bb,c=P[x[:,0]],P[x[:,1]],P[x[:,2]]; g=np.cross(bb-a,c-a); A=np.linalg.norm(g,axis=1)/2; g/=2*A[:,None]+1e-9; vn=N[x].mean(1); vn/=np.linalg.norm(vn,axis=1)[:,None]; d=(g*vn).sum(1); H=lambda z:np.histogram(z,bins=[-1.01,-.7,-.3,.3,.7,1.01],weights=A)[0].round(1)
    print('вершин',len(P),'треуг',len(x),'габариты',P.min(0).round(2),P.max(0).round(2),'площадь',A.sum().round(1)); print('геом. нормаль · нормаль вершин',H(d))
    C=P.mean(0)-[0,0,.35]; B=(a+bb+c)/3-C; B/=np.linalg.norm(B,axis=1)[:,None]; print('геом · наружу',H((g*B).sum(1)),'верш · наружу',H((vn*B).sum(1)))
    u=uv[x]; e1,e2=u[:,1]-u[:,0],u[:,2]-u[:,0]; q=np.abs(e1[:,0]*e2[:,1]-e1[:,1]*e2[:,0])/2/A; print('развёртка на м2, квантили',np.quantile(q,[.05,.25,.5,.75,.95]).round(2)); L=np.stack([np.linalg.norm(bb-a,axis=1),np.linalg.norm(c-bb,axis=1),np.linalg.norm(a-c,axis=1)],1); s=2*A/L.max(1)<.08; print('узкие (< 8 см): площадь',A[s].sum().round(2),'штук',s.sum())

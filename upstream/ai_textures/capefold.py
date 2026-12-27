"""capefold.py ВХОД.in ВЫХОД.out — сколько точек касается чужих участков ткани (<2 см при 14+ см по ткани), насколько плащ гуляет и как быстро дрожит"""
import sys,struct,numpy as np
S='/tmp/acb-graphics-lab/'
def load(i,o):
    b=open(S+i,'rb').read(); nv,nt,fr,ne=struct.unpack_from('<4i',b); p=16+nt*6+nv+ne*2; P=np.frombuffer(b,'<f4',fr*nv*3,p).reshape(fr,nv,3); ge=np.frombuffer(b,np.uint8,nv,16+nt*6); q=open(S+o,'rb').read(); n,f,_,_=struct.unpack_from('<4i',q); return P,ge,np.frombuffer(q,'<u2',f*3,16).reshape(-1,3),np.frombuffer(q,'<f4',fr*n*3,16+f*6).reshape(fr,n,3)
P,ge,T,X=load(*sys.argv[1:3]); n=X.shape[1]; st=max(1,len(X)//60); D=np.full((n,n),9.,np.float32); E=np.unique(np.sort(np.r_[T[:,[0,1]],T[:,[1,2]],T[:,[2,0]]],1),axis=0); L=np.median(np.linalg.norm(X[::st,E[:,0]]-X[::st,E[:,1]],axis=2),0); D[E[:,0],E[:,1]]=D[E[:,1],E[:,0]]=L; np.fill_diagonal(D,0); near=D<9
A=near.copy(); 
for _ in range(3): A=(A.astype(np.float32)@near.astype(np.float32))>0
hit=[]; 
for k in range(200,len(X),st): d=np.linalg.norm(X[k][:,None]-X[k][None],axis=2); hit.append(((d<.02)&~A).any(1).mean())
a=np.diff(X[200:]-X[200:].mean(1,keepdims=True),2,axis=0)*3600; print('касаний %.1f%%, рывки 50/99%%: %.0f/%.0f м/с2'%(100*np.mean(hit),*np.percentile(np.linalg.norm(a,axis=2),[50,99])))

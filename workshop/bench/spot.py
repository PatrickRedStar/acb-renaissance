"""spot.py LOG: a camera from which a sunlit street prop of that run is seen. Rays against the houses of lab/street.bin."""
import struct,sys,re,numpy as np
b=open('lab/street.bin','rb').read(); h=struct.unpack_from('<4I',b); q=64+4*h[3]; inst=[struct.unpack_from('<I12f',b,q+52*i) for i in range(h[2])]; q+=52*h[2]; M=[]
for i in range(h[1]):
    st,nv,nf,ns=struct.unpack_from('<4I',b,q); q+=16; v=np.frombuffer(b,'u1',st*nv,q).reshape(nv,st)[:,:8].copy().view('<i2').astype(float); f=np.frombuffer(b,'<u2',3*nf,q+st*nv).reshape(-1,3); q+=st*nv+6*nf; q+=-(st*nv+6*nf)%4+32*ns; M.append((v[:,:3]*abs(v[:,3:])*3.81481368e-6)[f])
it=[(m[1],float(m[2])/100,float(m[3])/100,float(m[4])/100) for m in re.finditer(r'item=(\w+) at_cm=(-?\d+) (-?\d+) (-?\d+)',open(sys.argv[1],errors='replace').read())]
P=np.array([x[1:] for x in it]); T=[]
for i in inst:
    w=np.array(i[1:]).reshape(3,4)
    if np.hypot(*(w[:2,3]-P[:,:2].mean(0)))<45: T.append(M[i[0]]@w[:,:3].T+w[:,3])
T=np.concatenate(T); T=T[(abs(T-P.mean(0)).min(1)[:,:2]<30).all(1)]; a,e,f=T[:,0],T[:,1]-T[:,0],T[:,2]-T[:,0]
def dist(o,d,far):
    global a,e,f
    p=np.cross(d,f); det=(e*p).sum(1); k=abs(det)>1e-9; inv=1/np.where(k,det,1); w=o-a; u=(w@np.array(1.0) if 0 else (w*p).sum(1))*inv; c=np.cross(w,e); v=(c@d)*inv; t=(f*c).sum(1)*inv; k&=(u>=0)&(v>=0)&(u+v<=1)&(t>1e-3); return min(far,t[k].min()) if k.any() else far
S=[np.array([np.cos(g)*np.cos(e),np.sin(g)*np.cos(e),np.sin(e)]) for e in np.radians((65,75)) for g in np.radians(range(0,360,30))]; L=np.array([[dist(p+(0,0,.35),u,80)>=80 for p in P] for u in S]); print('props',len(P),'in the sun by azimuth',L.sum(1),flush=True)
best=(-1,); lo,hi=T.min(1),T.max(1)
for i in range(0,len(P),2):
    K=T[((hi>P[i]-10)&(lo<P[i]+10)).all(1)]; a,e,f=K[:,0],K[:,1]-K[:,0],K[:,2]-K[:,0]
    for r in (3.5,5.):
        for g in np.radians(np.arange(0,360,20)):
            o=P[i]+(r*np.cos(g),r*np.sin(g),1.8)
            if min(dist(o,np.array([np.cos(x),np.sin(x),0]),9.) for x in np.radians(range(0,360,45)))<.8 or dist(o,np.array([0,0,-1.]),9)<1.2: continue
            m=P[i]-o; m/=np.linalg.norm(m); see=np.zeros(len(P),bool)
            for j in range(len(P)):
                d=P[j]+(0,0,.4)-o; l=np.linalg.norm(d); d/=l; see[j]=l<8 and d@m>.75 and dist(o,d,l)>=l-.05
            n=(L&see).sum(1); k=int(n.argmax())
            if n[k]>best[0]: best=(int(n[k]),k,o,P[i],[it[j][0] for j in np.nonzero(L[k]&see)[0]])
print(best[0],best[4],'sun',S[best[1]].round(3),'eye',best[2].round(2),'at',best[3].round(2))

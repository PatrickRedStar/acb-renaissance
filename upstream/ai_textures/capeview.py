"""capeview.py СЕТКА [кадры...] — слева плащ игры, справа своя ткань -> S/cape.jpg. Без кадров берёт самые быстрые места"""
import sys,struct,numpy as np; from PIL import Image,ImageDraw
S='/tmp/acb-graphics-lab/'; c=sys.argv[1]
b=open(f'{S}cape{c}.in','rb').read(); nv,nt,fr,ne=struct.unpack_from('<4i',b); o=16; ix=np.frombuffer(b,'<u2',nt*3,o).reshape(-1,3); o+=nt*6+nv+ne*2; P=np.frombuffer(b,'<f4',fr*nv*3,o).reshape(fr,nv,3)
q=open(f'{S}cape{c}.out','rb').read(); np_,nft,_,_=struct.unpack_from('<4i',q); ft=np.frombuffer(q,'<u2',nft*3,16).reshape(-1,3); X=np.frombuffer(q,'<f4',fr*np_*3,16+nft*6).reshape(fr,np_,3)
ctr=P.mean(1); v=np.zeros((fr,3)); v[6:-6]=(ctr[12:]-ctr[:-12])*5; sp=np.linalg.norm(v,axis=1); print('скорость макс %.1f'%sp.max(),'бег с кадра',int((sp>4).argmax()))
if len(sys.argv)>2: K=[int(x) for x in sys.argv[2:]]
else:
    k=int((np.convolve(sp,np.ones(40)/40,'same')).argmax()); K=list(range(k-30,k+30,10))
def draw(V,T,cen,dirv,col=(225,225,230),Z=330,W=400,H=420):
    im=Image.new('RGB',(W,H),(92,104,118)); d=ImageDraw.Draw(im); f=np.array([dirv[0],dirv[1],0.]); f=f/max(np.linalg.norm(f),1e-6) if np.linalg.norm(f)>.3 else np.array([0,1.,0]); s=np.array([-f[1],f[0],0]); e=(f*.8+s*.6); r=np.array([-e[1],e[0],0]); q=V-cen; x=q@r; y=q[:,2]; z=q@e; fn=np.cross(V[T[:,1]]-V[T[:,0]],V[T[:,2]]-V[T[:,0]]); vn=np.zeros_like(V); kq=np.unique(V.round(5),axis=0,return_inverse=True)[1].ravel(); an=np.zeros((kq.max()+1,3)); [np.add.at(an,kq[T[:,j]],fn) for j in range(3)]; vn=an[kq]; n=vn[T].mean(1); l=np.linalg.norm(n,axis=1)+1e-12; n/=l[:,None]; L=np.array([.3,-.5,.8]); L/=np.linalg.norm(L)
    for i in np.argsort(-z[T].mean(1)): fc=(fn[i]@e)<0; k=.35+.65*abs(n[i]@L); cc=col if fc else (170,40,40); d.polygon([(W/2+x[j]*Z,H*.42-y[j]*Z) for j in T[i]],fill=tuple(int(a*k) for a in cc))
    return im
im=Image.new('RGB',(400*len(K),840))
for i,k in enumerate(K):
    cen=P[k].mean(0)*[1,1,1]; im.paste(draw(P[k],ix,cen,v[k]),(400*i,0)); im.paste(draw(X[k],ft,cen,v[k]),(400*i,420))
im.save(S+'cape.jpg',quality=90); print(K)

"""capesheet.py ВХОД.in КАДР ШАГ ЧИСЛО ФАЙЛ... — вид на плащ сзади по ходу бега: строка на файл («-» — движение игры) -> S/capesheet.jpg. Красное — лицо, серое — подкладка"""
import sys,struct,numpy as np; from PIL import Image,ImageDraw
S='/tmp/acb-graphics-lab/'; b=open(S+sys.argv[1],'rb').read(); nv,nt,fr,ne=struct.unpack_from('<4i',b); ix=np.frombuffer(b,'<u2',nt*3,16).reshape(-1,3).astype(int); ge=np.frombuffer(b,np.uint8,nv,16+nt*6); P=np.frombuffer(b,'<f4',fr*nv*3,16+nt*6+nv+ne*2).reshape(fr,nv,3); k0,st,n=map(int,sys.argv[2:5]); K=[k0+i*st for i in range(n)]; an=ge==0; W,H,Z=250,300,215
def load(o):
    if o=='-': return ix,P
    q=open(S+o,'rb').read(); m,f,r,_=struct.unpack_from('<4i',q); return np.frombuffer(q,'<u2',f*3,16).reshape(-1,3).astype(int),np.frombuffer(q,'<f4',r*m*3,16+f*6).reshape(r,m,3)
o=Image.new('RGB',(W*n,H*len(sys.argv[5:])),(96,108,120))
for r,a in enumerate(sys.argv[5:]):
    T,X=load(a)
    for i,k in enumerate(K):
        v=P[min(k+8,fr-1)][an].mean(0)-P[max(k-8,0)][an].mean(0); f=np.array([v[0],v[1],0.]); f/=max(np.linalg.norm(f),1e-6); s=np.array([f[1],-f[0],0]); c=P[k][an].mean(0); q=X[k]-c; x=q@s; y=q[:,2]; z=-(q@f); im=Image.new('RGB',(W,H),(96,108,120)); d=ImageDraw.Draw(im); fn=np.cross(X[k][T[:,1]]-X[k][T[:,0]],X[k][T[:,2]]-X[k][T[:,0]]); fn/=np.linalg.norm(fn,axis=1,keepdims=True)+1e-9; L=np.array([.3,.4,.85])@np.array([s,-f,[0,0,1]]); face=(fn@-f)
        for t in np.argsort(z[T].mean(1)): g=.35+.65*abs(fn[t]@L); cc=(190,30,24) if face[t]>0 else (205,205,205); d.polygon([(W*.5+x[j]*Z,H*.2-y[j]*Z) for j in T[t]],fill=tuple(int(u*g) for u in cc))
        o.paste(im,(W*i,H*r))
o.save(S+'capesheet.jpg',quality=90)

"""plants_view.py файл выход id... — рисует сетки растений без игры: спереди и сверху-сбоку, с текстурой и порогом прозрачности; id через + рисуются вместе"""
import sys,numpy as np; sys.path.insert(0,'ai_textures')
from plants_read import read; from plants_sum import pos; from covers import hd; from PIL import Image,ImageDraw
_T={}
def tex(k):
    if k not in _T: a=next(x for x in hd(k) if max(x.shape[:2])<=512).astype(np.float32); _T[k]=a if a.shape[2]==4 else np.dstack([a,np.full(a.shape[:2],255,np.float32)])
    return _T[k]
def ras(parts,yaw,pit,S=420,box=None):      # parts: (P nv*3, uv nv*2, ix, key, порог, N)
    c,s=np.cos(yaw),np.sin(yaw); R=np.array([[c,-s,0],[s,c,0],[0,0,1]]); c,s=np.cos(pit),np.sin(pit); R=np.array([[1,0,0],[0,c,s],[0,-s,c]])@R
    A=np.vstack([p[0][np.unique(p[2])] for p in parts]); ce=(A.min(0)+A.max(0))/2; r=box or np.linalg.norm(np.ptp(A,axis=0))/2; im=np.zeros((S,S,3),np.float32)+np.array([120,130,150]); Z=np.full((S,S),1e9,np.float32)
    for P,uv,ix,key,th,N in parts:
        t=tex(key); q=(P-ce)@R.T; X=q[:,0]/r*S/2+S/2; Y=-q[:,2]/r*S/2+S/2; D=q[:,1]; L=.62+.38*np.clip(N@np.array([.4,-.5,.77]),-1,1) if N is not None else np.ones(len(P))
        for a,b,c_ in ix:
            x0,x1=max(int(min(X[a],X[b],X[c_])),0),min(int(max(X[a],X[b],X[c_]))+2,S); y0,y1=max(int(min(Y[a],Y[b],Y[c_])),0),min(int(max(Y[a],Y[b],Y[c_]))+2,S)
            if x1<=x0 or y1<=y0: continue
            gx,gy=np.meshgrid(np.arange(x0,x1)+.5,np.arange(y0,y1)+.5); de=(Y[b]-Y[c_])*(X[a]-X[c_])+(X[c_]-X[b])*(Y[a]-Y[c_])
            if abs(de)<1e-6: continue
            w0=((Y[b]-Y[c_])*(gx-X[c_])+(X[c_]-X[b])*(gy-Y[c_]))/de; w1=((Y[c_]-Y[a])*(gx-X[c_])+(X[a]-X[c_])*(gy-Y[c_]))/de; w2=1-w0-w1; m=(w0>=-1e-4)&(w1>=-1e-4)&(w2>=-1e-4)
            z=w0*D[a]+w1*D[b]+w2*D[c_]; m&=z<Z[y0:y1,x0:x1]
            if not m.any(): continue
            u=w0*uv[a,0]+w1*uv[b,0]+w2*uv[c_,0]; v=w0*uv[a,1]+w1*uv[b,1]+w2*uv[c_,1]; h,w=t.shape[:2]; tx=t[(np.floor((v%1)*h)).astype(int)%h,(np.floor((u%1)*w)).astype(int)%w]; m&=tx[...,3]>=th; l=(w0*L[a]+w1*L[b]+w2*L[c_])[...,None]
            im[y0:y1,x0:x1][m]=(tx[...,:3]*l)[m]; Z[y0:y1,x0:x1][m]=z[m]
    return Image.fromarray(im.clip(0,255).astype(np.uint8))
def part(m):
    uv=m['A']['uv'][0].astype(np.float32)*16/32767; n=m['A']['nrm'][0][:,:3].astype(np.float32)/127.5-1 if 'nrm' in m['A'] else None; return pos(m),uv,m['ix'],m['T'][0],m['R'][1],n
if __name__=='__main__':
    M,_=read(sys.argv[1],32 if "b.bin" in sys.argv[1] else 140); ids=sys.argv[3:]; W=min(len(ids),4); o=Image.new('RGB',(420*W,840*((len(ids)+W-1)//W))); D=ImageDraw.Draw(o)
    for i,g in enumerate(ids):
        ps=[part(M[int(k)]) for k in g.split('+')]; x,y=420*(i%W),840*(i//W); o.paste(ras(ps,.4,.12),(x,y)); o.paste(ras(ps,1.2,.8),(x,y+420)); D.text((x+4,y+4),f"#{g} {sum(M[int(k)]['n'] for k in g.split('+'))} тр",fill=(255,255,0),font_size=16)
    o.save(sys.argv[2])

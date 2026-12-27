"""Карта высоты соломы для слоёв сена: gfx/hd/s_<ключ>.tex (L8, 1024). Родная карта рельефа даёт крупную укладку, яркость HD-картинки даёт отдельные соломины."""
import os,sys,struct,numpy as np; sys.path.insert(0,"ai_textures")
from PIL import Image; from covers import hd; from cmpmean import M; import ndlite as nd
W,N="ai_textures/work_v4",1024
PAIR={0xc7f31236:0xa2d8c089,0x464f1673:0x53625367,0x78102db4:0x378a1055,0xa04336a9:0x55ed8d2a,0x1131b5bd:0x09b68bef}
up=lambda a: np.asarray(Image.fromarray(np.pad(a,8,"wrap").astype(np.float32)).resize((N+16*N//a.shape[1],N+16*N//a.shape[0]),Image.BICUBIC))[8*N//a.shape[0]:,8*N//a.shape[1]:][:N,:N]
wb=lambda a,s: np.fft.irfft2(np.fft.rfft2(a)*np.exp(-2*(np.pi*s)**2*(np.fft.fftfreq(a.shape[0])[:,None]**2+np.fft.rfftfreq(a.shape[1])[None]**2)),a.shape)
def height(k,sgn=1):
    n=np.load(f"{W}/in/{PAIR[k]:08x}.npy")[...,:3].astype(np.float32)/127.5-1; z=np.maximum(n[...,2],.2); p,q=-n[...,0]/z,sgn*n[...,1]/z; p-=p.mean(); q-=q.mean()
    fx,fy=np.fft.fftfreq(p.shape[1])[None]*2*np.pi,np.fft.fftfreq(p.shape[0])[:,None]*2*np.pi; d=fx**2+fy**2; d[0,0]=1; hn=np.real(np.fft.ifft2((-1j*fx*np.fft.fft2(p)-1j*fy*np.fft.fft2(q))/d)); hn-=wb(hn,24)
    c=next(a for a in hd(k) if max(a.shape[:2])<=N)[...,:3].mean(-1); c=up(c) if c.shape[0]<N else c; l=wb(c,.8)-wb(c,48)
    return hn,l
LOW=float(os.environ.get("LOW",".62"))      # доля пологих пучков; остальное — сами соломины, чтобы они не вытягивались стенкой
def rk(h): r=np.empty(h.size,np.float32); r[np.argsort(h,None)]=np.linspace(0,1,h.size); return r.reshape(h.shape)
def lic(f,c,n=16):      # усреднение вдоль направления соломины: высота по её длине ровная, без бусин
    g=wb(c,1.2); gy,gx=(np.roll(g,-1,0)-np.roll(g,1,0),np.roll(g,-1,1)-np.roll(g,1,1)); a,b,m=wb(gx*gx,3),wb(gy*gy,3),wb(gx*gy,3); t=.5*np.arctan2(2*m,a-b)+np.pi/2; dx,dy=np.cos(t).astype(np.float32),np.sin(t).astype(np.float32); Y,X=np.mgrid[:N,:N].astype(np.float32); s=f.copy()
    for q in (1,-1):
        x,y,px,py=X.copy(),Y.copy(),q*dx,q*dy
        for _ in range(n):
            x+=px; y+=py; i,j=y.round().astype(int)%N,x.round().astype(int)%N; s+=f[i,j]; ex,ey=dx[i,j],dy[i,j]; z=np.where(ex*px+ey*py<0,-1,1); px,py=ex*z,ey*z
    return s/(2*n+1)
def build(k,v=False):
    hn,l=height(k); H=up(hn); print(M[k][0],"связь рельефа с яркостью: прямая %.2f, с обратной осью %.2f"%(np.corrcoef(H.ravel(),l.ravel())[0,1],np.corrcoef(up(height(k,-1)[0]).ravel(),l.ravel())[0,1]))
    if np.corrcoef(up(height(k,-1)[0]).ravel(),l.ravel())[0,1]>np.corrcoef(H.ravel(),l.ravel())[0,1]: H=up(height(k,-1)[0])
    L=wb(H/H.std()+.6*l/l.std(),7); L=rk(L); f=wb(l,.7)-wb(l,5); f=rk(lic(f,wb(l,.7)))**1.6; r=wb(rk(LOW*L+(1-LOW)*f),.6).clip(0,1); a=(r*255).round().astype(np.uint8)
    o=[]; im=Image.fromarray(a)
    for s in range(11): o.append(np.asarray(im.resize((max(N>>s,1),)*2,Image.BOX)).tobytes())
    open(f"gfx/hd/s_{k:08x}.tex","wb").write(b"HD01"+struct.pack("<4I",N,N,50,11)+b"".join(o)); return a
if __name__=="__main__":
    sh=Image.new("RGB",(1500,1000))
    for i,k in enumerate(PAIR):
        a=build(k)
        if i<3: c=next(x for x in hd(k) if max(x.shape[:2])<=N)[...,:3].astype(np.uint8); sh.paste(Image.fromarray(c).resize((500,500)).crop((0,0,500,500)),(i*500,0)); sh.paste(Image.fromarray(a).resize((500,500)),(i*500,500))
    sh.save("/tmp/acb-graphics-lab/hayh.jpg",quality=88)

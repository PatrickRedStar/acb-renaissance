"""Слежение за предметом при движении камеры: рамка едет за ним, потом кадры совмещены -> что мигает. track.py видео x0 y0 x1 y1 с кадров [масштаб] -> S/track.jpg: 6 соседних кадров, карта мигания; число: мигание (вторая разность по времени) на единицу детальности"""
import sys,subprocess,numpy as np
from PIL import Image
S='/tmp/acb-graphics-lab/'; v=sys.argv[1]; x0,y0,x1,y1=map(int,sys.argv[2:6]); t=float(sys.argv[6]); N=int(sys.argv[7]); w,h=x1-x0,y1-y0; W,H=2560,1440
r=subprocess.run(['ffmpeg','-v','error','-ss',str(t),'-i',v,'-frames:v',str(N),'-pix_fmt','rgb24','-f','rawvideo','-'],stdout=subprocess.PIPE).stdout; F=np.frombuffer(r,np.uint8).reshape(-1,H,W,3); G=F.mean(3,dtype=np.float32)
win=np.outer(np.hanning(h),np.hanning(w)).astype(np.float32); fy=np.fft.fftfreq(h)[:,None]; fx=np.fft.rfftfreq(w)[None]
def pc(a,b):
    A=np.fft.rfft2((a-a.mean())*win); B=np.fft.rfft2((b-b.mean())*win); X=A*np.conj(B); r=np.fft.irfft2(X/(np.abs(X)+1e-2*np.abs(X).max()+1e-9),(h,w)); i=int(r.argmax()); y,x=divmod(i,w); q=lambda m,c,p:.5*(m-p)/(m-2*c+p-1e-9)
    return (y-h if y>h//2 else y)+float(np.clip(q(r[y-1,x],r[y,x],r[(y+1)%h,x]),-.5,.5)),(x-w if x>w//2 else x)+float(np.clip(q(r[y,x-1],r[y,x],r[y,(x+1)%w]),-.5,.5))
px,py=float(x0),float(y0); vx=vy=0.; C=[]; P=[]; K=[]
for i in range(len(G)):
    gx,gy=px+vx,py+vy; ix,iy=int(round(np.clip(gx,0,W-w))),int(round(np.clip(gy,0,H-h))); c=G[i][iy:iy+h,ix:ix+w]
    if i:
        d=pc(c,C[-1][0]); nx,ny=ix+d[1]+(C[-1][1]-0),iy+d[0]+(C[-1][2]-0)
        if abs(d[1])<w*.3 and abs(d[0])<h*.3: vx,vy=nx-px,ny-py; px,py=nx,ny
        ix,iy=int(round(np.clip(px,0,W-w))),int(round(np.clip(py,0,H-h))); c=G[i][iy:iy+h,ix:ix+w]
    fxr,fyr=px-ix,py-iy; C.append((c,fxr*0,fyr*0)); P.append((px,py)); K.append(np.fft.irfft2(np.fft.rfft2(c)*np.exp(2j*np.pi*(fy*fyr+fx*fxr)),(h,w)))
K=np.array(K,np.float32); P=np.array(P); sp=np.hypot(*np.diff(P,axis=0).T); mv=sp>.3; D2=np.abs(K[1:-1]*2-K[:-2]-K[2:])/2; m=(mv[:-1]&mv[1:]); det=np.abs(np.diff(K,axis=2)).mean()
fl=D2[m].mean() if m.any() else -1; print('кадров',len(K),'путь %.0f точек, скорость сред %.1f'%(np.hypot(*(P[-1]-P[0])),sp.mean()),'мигание в движении %.2f, стоя %.2f, детальность %.2f, доля %.2f'%(fl,D2[~m].mean() if (~m).any() else -1,det,fl/det))
z=D2[m].mean(0) if m.any() else D2.mean(0); j=[i for i in range(len(m)-6) if m[i:i+5].all()]; k=(j[len(j)//2] if j else 0)+1; s=max(1,int(660//w)); o=Image.new('RGB',(w*s*3,h*s*3))
for q in range(6):
    i=min(k+q,len(F)-1); ix,iy=int(round(np.clip(P[i][0],0,W-w))),int(round(np.clip(P[i][1],0,H-h))); o.paste(Image.fromarray(F[i][iy:iy+h,ix:ix+w]).resize((w*s,h*s),Image.LANCZOS),(q%3*w*s,q//3*h*s))
o.paste(Image.fromarray(np.clip(z*10,0,255).astype(np.uint8)).resize((w*s,h*s)),(0,2*h*s)); o.save(S+'track.jpg',quality=93); np.save(S+'track.npy',z)

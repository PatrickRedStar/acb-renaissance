"""Дрожание участка: кадры подряд совмещаются по сдвигу (до долей точки), остаток = мигание. shim.py видео x0 y0 x1 y1 [с] [кадров] -> числа, S/shim.jpg: 6 кадров подряд и карта остатка"""
import sys,subprocess,numpy as np
from PIL import Image
S='/tmp/acb-graphics-lab/'; v=sys.argv[1]; x0,y0,x1,y1=map(int,sys.argv[2:6]); t=float(sys.argv[6]) if len(sys.argv)>6 else 0; N=int(sys.argv[7]) if len(sys.argv)>7 else 60; w,h=x1-x0,y1-y0
r=subprocess.run(['ffmpeg','-v','error','-ss',str(t),'-i',v,'-frames:v',str(N),'-vf',f'crop={w}:{h}:{x0}:{y0}','-pix_fmt','rgb24','-f','rawvideo','-'],stdout=subprocess.PIPE).stdout; F=np.frombuffer(r,np.uint8).reshape(-1,h,w,3); G=F.astype(np.float32).mean(3)
win=np.outer(np.hanning(h),np.hanning(w)).astype(np.float32); fy=np.fft.fftfreq(h)[:,None]; fx=np.fft.rfftfreq(w)[None]
def shift(a,b):      # сдвиг b->a с точностью ~0.1 точки
    A=np.fft.rfft2((a-a.mean())*win); B=np.fft.rfft2((b-b.mean())*win); X=A*np.conj(B); r=np.fft.irfft2(X/(np.abs(X)+1e-3*np.abs(X).max()),(h,w)); i=int(r.argmax()); y,x=divmod(i,w); g=lambda m,c,p:(m-p)/(2*(m-2*c+p)-1e-9) if 0 else .5*(m-p)/(m-2*c+p-1e-9)
    dy=g(r[y-1,x],r[y,x],r[(y+1)%h,x]); dx=g(r[y,x-1],r[y,x],r[y,(x+1)%w]); return (y-h if y>h//2 else y)+dy,(x-w if x>w//2 else x)+dx
def mv(b,d): return np.fft.irfft2(np.fft.rfft2(b)*np.exp(-2j*np.pi*(fy*d[0]+fx*d[1])),(h,w))
E=[];D=[]
for i in range(1,len(G)):
    d=shift(G[i],G[i-1]); m=np.abs(G[i]-mv(G[i-1],d))[8:-8,8:-8]; E.append(m); D.append(np.hypot(*d))
E=np.array(E); D=np.array(D); det=np.abs(np.diff(G[0],axis=1)).mean(); st=D<.05; print('кадров',len(G),'сдвиг за кадр сред %.2f макс %.2f; остаток: всего %.2f, стоя %.2f, в движении %.2f; детальность %.2f'%(D.mean(),D.max(),E.mean(),E[st].mean() if st.any() else -1,E[~st].mean() if (~st).any() else -1,det))
k=int(np.argmax(np.convolve(E.mean((1,2)),np.ones(5),'valid'))); s=max(1,int(640//w)); o=Image.new('RGB',(w*s*3,h*s*2+h*s))
for j in range(6): o.paste(Image.fromarray(F[min(k+j,len(F)-1)]).resize((w*s,h*s),Image.LANCZOS),(j%3*w*s,j//3*h*s))
q=np.clip(E.mean(0)*12,0,255).astype(np.uint8); o.paste(Image.fromarray(q).resize((w*s,h*s)),(0,2*h*s)); q=np.clip(E[k:k+5].max(0)*6,0,255).astype(np.uint8); o.paste(Image.fromarray(q).resize((w*s,h*s)),(w*s,2*h*s)); o.save(S+'shim.jpg',quality=93)

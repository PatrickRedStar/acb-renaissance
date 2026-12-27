"""Карта мигания всего экрана при движении: каждый кусок 64x64 совмещается с прошлым и следующим кадром своим сдвигом (ближнее и дальнее едут по-разному), остаток делится на детальность. flmap.py видео с кадров -> S/flmap.jpg, худшие места"""
import sys,subprocess,numpy as np
from PIL import Image
S='/tmp/acb-graphics-lab/'; v,t,N=sys.argv[1],float(sys.argv[2]),int(sys.argv[3]); W,H=2560,1408; B,st=64,32
r=subprocess.run(['ffmpeg','-v','error','-ss',str(t),'-i',v,'-frames:v',str(N),'-vf',f'crop={W}:{H}:0:0,format=gray','-f','rawvideo','-'],stdout=subprocess.PIPE).stdout; F=np.frombuffer(r,np.uint8).reshape(-1,H,W).astype(np.float32)
win=np.outer(np.hanning(B),np.hanning(B)).astype(np.float32); fy=np.fft.fftfreq(B)[:,None].astype(np.float32); fx=np.fft.rfftfreq(B)[None].astype(np.float32); core=slice(16,48)
def tiles(a): return np.lib.stride_tricks.sliding_window_view(a,(B,B))[::st,::st].reshape(-1,B,B)
def match(c,p):
    A=np.fft.rfft2((c-c.mean((1,2),keepdims=True))*win); Bf=np.fft.rfft2((p-p.mean((1,2),keepdims=True))*win); X=A*np.conj(Bf); r=np.fft.irfft2(X/(np.abs(X)+.02*np.abs(X).max((1,2),keepdims=True)+1e-6),(B,B)); i=r.reshape(len(r),-1).argmax(1); y,x=i//B,i%B; k=np.arange(len(r)); q=lambda m,c,p:np.clip(.5*(m-p)/(m-2*c+p-1e-9),-.5,.5)
    dy=np.where(y>B//2,y-B,y)+q(r[k,y-1,x],r[k,y,x],r[k,(y+1)%B,x]); dx=np.where(x>B//2,x-B,x)+q(r[k,y,x-1],r[k,y,x],r[k,y,(x+1)%B]); m=np.fft.irfft2(np.fft.rfft2(p)*np.exp(-2j*np.pi*(fy*dy[:,None,None]+fx*dx[:,None,None])),(B,B)); return np.abs(c-m)[:,core,core].mean((1,2)),np.hypot(dx,dy)
E=[];Dt=[]
for i in range(1,len(F)-1):
    if np.abs(F[i]-F[i-1])[::8,::8].mean()<.8: continue
    c=tiles(F[i]); a,s1=match(c,tiles(F[i-1])); b,s2=match(c,tiles(F[i+1])); e=np.minimum(a,b); e[(s1>28)|(s2>28)]=np.nan; E.append(e); Dt.append(np.abs(np.diff(c[:,core,core],axis=2)).mean((1,2)))
if not E: print('движения нет'); sys.exit()
ny,nx=(H-B)//st+1,(W-B)//st+1; e=np.nanmedian(np.array(E),0).reshape(ny,nx); d=np.median(np.array(Dt),0).reshape(ny,nx); q=e/(d+1.5); q[:9,:9]=0; print('кадров',len(E),'мигание сред %.2f, 95%% %.2f; на детальность сред %.2f'%(np.nanmean(e),np.nanpercentile(e,95),np.nanmean(q))); np.save(S+'flmap.npy',np.stack([e,d]))
im=subprocess.run(['ffmpeg','-v','error','-ss',str(t+N/120),'-i',v,'-frames:v','1','-vf',f'crop={W}:{H}:0:0','-pix_fmt','rgb24','-f','rawvideo','-'],stdout=subprocess.PIPE).stdout; im=np.frombuffer(im,np.uint8).reshape(H,W,3).astype(np.float32); m=np.nan_to_num(np.kron(np.clip((e-3)/9,0,1),np.ones((st,st))))
M=np.zeros((H,W),np.float32); M[16:16+m.shape[0],16:16+m.shape[1]]=m[:H-16,:W-16]; o=im*(1-.6*M[...,None])+np.array([255,0,255])*.6*M[...,None]; Image.fromarray(o.astype(np.uint8)).resize((1600,880)).save(S+'flmap.jpg',quality=88)

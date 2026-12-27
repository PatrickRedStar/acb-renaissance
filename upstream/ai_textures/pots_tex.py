"""Глина для горшков: родная картинка (её HD) + следы круга, зерно, крапины, трещины -> gfx/hd/*.tex 2048; прежние файлы лежат в gfx/hd_was. pots_tex.py [превью]"""
import sys,os,io,struct,shutil,numpy as np; sys.path.insert(0,'ai_textures')
from cmpmean import dds
from PIL import Image
S='/tmp/acb-graphics-lab/'; W=2048; R=np.random.default_rng(7)
def rd(k):
    p=f'gfx/hd_was/{k}.tex'; p=p if os.path.exists(p) else f'gfx/hd/{k}.tex'; b=open(p,'rb').read(); w,h,f,m=struct.unpack_from('<2I4sI',b,4); return np.asarray(dds(w,h,f,b[20:20+w*h//(2 if f==b'DXT1' else 1)]),np.float32)[...,:3]
def up(a):      # развёртка по кругу замкнута по u, поэтому края подставляем с другой стороны
    h,w=a.shape[:2]; p=16; q=np.pad(a,((p,p),(p,p),(0,0)),'wrap'); k=W//w; return np.asarray(np.stack([np.asarray(Image.fromarray(q[...,c]).resize((q.shape[1]*k,q.shape[0]*k),Image.BICUBIC)) for c in range(a.shape[2])],-1))[p*k:-p*k,p*k:-p*k]
fy,fx=np.meshgrid(np.fft.fftfreq(W),np.fft.rfftfreq(W),indexing='ij')
def noise(lo,hi,ax=1.,ay=1.):      # бесшовный шум с размером пятна от lo до hi точек; ax, ay — вытянутость
    f=np.hypot(fx*ax,fy*ay)+1e-9; g=np.exp(-(f*lo)**2*2)-np.exp(-(f*hi)**2*2); n=np.fft.irfft2(np.fft.rfft2(R.standard_normal((W,W),np.float32))*g,(W,W)); return (n/n.std()).astype(np.float32)
def blur(a,s): return np.fft.irfft2(np.fft.rfft2(a)*np.exp(-2*(np.pi*s)**2*(fx**2+fy**2)),(W,W)).astype(np.float32)
smooth=lambda x,a,b: (lambda t:t*t*(3-2*t))(np.clip((x-a)/(b-a),0,1))
def height():
    v=np.arange(W)[:,None]/W; wob=noise(200,900)*.0016; p=(v+wob)*46+blur(np.repeat(R.standard_normal((W,1)),W,1).astype(np.float32),60)*0
    ring=np.sin(2*np.pi*(v+wob)*46+1.7*np.sin(2*np.pi*v*7))*(.55+.45*np.tanh(noise(120,700)))+.45*noise(3,26,14.,1.)      # витки пальцев и тонкие бороздки вдоль круга
    grain=.55*noise(1.4,5)+.45*noise(4,14); lump=noise(40,160)
    pits=smooth(noise(3,9),2.35,3.1); temper=smooth(noise(3,8),2.45,3.0)      # выбоины; крупинки шамота
    ridge=1-np.abs(noise(60,420)); crack=smooth(ridge,.975,.997)*smooth(noise(90,400),.9,1.7)      # волосяные трещины — не везде
    chip=smooth(noise(26,90)+.35*noise(5,20),2.05,2.35)      # отколы обмазки
    return ring,grain,lump,pits,temper,crack,chip
if __name__=='__main__':
    ring,grain,lump,pits,temper,crack,chip=height(); H=.9*ring+.42*grain+.7*lump-2.6*pits+.9*temper-2.0*crack-2.2*chip      # рельеф, условные единицы
    ao=np.clip((H-blur(H,9))*.05,-.22,.12); out={}
    for k in ('7e5df3fd','6db4f7c8','d9cb46aa','9fa29af2'):
        a=up(rd(k)); m=a.reshape(-1,3).mean(0); L=1+ao+.035*grain+.045*noise(200,900)+.02*ring; c=a*L[...,None]; warm=np.array([1.16,1.,.84],np.float32); pale=np.array([176,150,118],np.float32)*(m.mean()/84)
        t=.10*np.tanh(noise(90,500))[...,None]; c=c*(1+t*(warm-1)*2); c+=(pale-c)*(.30*temper+.34*chip+.16*smooth(noise(4,16),1.6,2.6))[...,None]; c*=(1-.38*crack-.30*pits)[...,None]; dust=smooth(-(H-blur(H,30)),.4,2.6)*smooth(noise(120,600),-.2,1.2); c+=(np.array([148,132,108],np.float32)*(m.mean()/84)-c)*(.22*dust)[...,None]
        c*=(m/c.reshape(-1,3).mean(0)); out[k]=np.clip(c,0,255)
    n=up(rd('7fda2d65')); x=(n[...,0]-127.5)/127.5; y=(n[...,1]-127.5)/127.5; K=.052; gx=(np.roll(H,-1,1)-np.roll(H,1,1))*.5; gy=(np.roll(H,-1,0)-np.roll(H,1,0))*.5; x=x-K*4*gx; y=y-K*4*gy; l=np.maximum(np.hypot(x,y)/.93,1); x/=l; y/=l; z=np.sqrt(np.maximum(1-x*x-y*y,.02)); out['7fda2d65']=np.clip(np.stack([x,y,z],-1)*127.5+127.5,0,255)
    print({k:(v.reshape(-1,3).mean(0).round(1).tolist(),v.reshape(-1,3).std(0).round(1).tolist()) for k,v in out.items()})
    o=Image.new('RGB',(1600,800)); o.paste(Image.fromarray(out['7e5df3fd'].astype(np.uint8)).resize((800,800),Image.LANCZOS),(0,0)); o.paste(Image.fromarray(out['7e5df3fd'].astype(np.uint8)).crop((700,700,1100,1100)).resize((800,800)),(800,0)); o.save(S+'vt2.jpg',quality=92)
    if len(sys.argv)<2:
        os.makedirs('gfx/hd_was',exist_ok=True)
        for k,v in out.items():
            if not os.path.exists(f'gfx/hd_was/{k}.tex'): shutil.copy2(f'gfx/hd/{k}.tex',f'gfx/hd_was/{k}.tex')
            d=[]; im=v.astype(np.float32); w=W
            while True:
                t=io.BytesIO(); q=im.copy()
                if k=='7fda2d65': u=q/127.5-1; u/=np.linalg.norm(u,axis=2,keepdims=True)+1e-6; q=u*127.5+127.5
                Image.fromarray(np.dstack([q.round().clip(0,255).astype(np.uint8),np.full(q.shape[:2],255,np.uint8)])).save(t,'DDS',pixel_format='DXT1'); d.append(t.getvalue()[128:])
                if w==1: break
                w//=2; im=im.reshape(w,2,w,2,3).mean((1,3))
            b=struct.pack('<4s2I4sI',b'HD01',W,W,b'DXT1',len(d))+b''.join(d); p=f'gfx/hd/{k}.tex'; open(p+'.tmp','wb').write(b); os.replace(p+'.tmp',p); print(k,len(b),'уровней',len(d))

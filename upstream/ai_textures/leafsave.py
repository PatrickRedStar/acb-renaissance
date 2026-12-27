"""leafsave.py КЛЮЧ ФАЙЛ.npy — RGBA в gfx/hd/КЛЮЧ.tex (DXT5), доля непрозрачного по мипам как у родной картинки; прежний файл в gfx/hd_was"""
import sys,os,io,struct,shutil,numpy as np; from PIL import Image
K,f=sys.argv[1:3]; q=np.load(f).astype(np.float32); H,W=q.shape[:2]; a0=(q[...,3]>128).mean(); d=[]; os.makedirs('gfx/hd_was',exist_ok=True)
if not os.path.exists(f'gfx/hd_was/{K}.tex'): shutil.copy2(f'gfx/hd/{K}.tex',f'gfx/hd_was/{K}.tex')
while True:
    u=q.copy()
    if len(d) and min(q.shape[:2])>=4: z=u[...,3]; u[...,3]=np.clip(z*next((t for t in np.linspace(1,2.4,29) if (z*t>128).mean()>=a0*.98),2.4),0,255)
    t=io.BytesIO(); Image.fromarray(u.round().clip(0,255).astype(np.uint8)).save(t,'DDS',pixel_format='DXT5'); d.append(t.getvalue()[128:])
    if q.shape[0]==1 and q.shape[1]==1: break
    a=2 if q.shape[0]>1 else 1; b=2 if q.shape[1]>1 else 1; q=q.reshape(q.shape[0]//a,a,q.shape[1]//b,b,4).mean((1,3))
b=struct.pack('<4s2I4sI',b'HD01',W,H,b'DXT5',len(d))+b''.join(d); p=f'gfx/hd/{K}.tex'; open(p+'.tmp','wb').write(b); os.replace(p+'.tmp',p); print('записано',len(b)>>20,'МБ, уровней',len(d),'непрозрачно %.3f'%a0)

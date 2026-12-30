"""pit.py [СБОРКА/maps] : ложная яма в карте высот пола арены гробницы (w_fa5d36d6): провал поднят до уровня плит вокруг, трещины взяты из карты цвета. Остальное и формат прежние -> maps/"""
from scan import *; from PIL import ImageFilter
k='fa5d36d6'; src=IN/f'w_{k}.tex'; b=src.read_bytes(); w,h,f,n=struct.unpack('<2I4sI',b[4:20]); assert f==b'2\0\0\0'; a=next(levels(b))[...,0]; s=w/512; g=lambda m,r: np.asarray(Image.fromarray(np.asarray(m,'f4').clip(0,255).astype('u1')).filter(ImageFilter.GaussianBlur(r)),'f4')
B=(slice(int(36*s),int(150*s)),slice(int(228*s),int(352*s))); t=a[B]; q=g(t,5*s/2); low=q<225; low[:3]=low[-3:]=0; M=np.asarray(Image.fromarray(low.astype('u1')*255).filter(ImageFilter.MaxFilter(int(3*s)|1)),'f4')/255; M=g(M*255,1.5*s)/255
c=[x for x in levels((IN/f'{k}.tex').read_bytes()) if x.shape[:2]==(h,w)][0][...,:3].mean(-1)[B]; crack=(c-g(c,4*s)).clip(None,0)*2.2; base=float(np.median(t[~low])); new=t+(np.clip(base+crack,120,255)-t)*M
o=a.copy(); o[B]=new; out=[]; x=o; 
for l in range(n):
    if l: x=x[:max(x.shape[0]//2*2,1),:max(x.shape[1]//2*2,1)]; x=x.reshape(max(x.shape[0]//2,1),-1,max(x.shape[1]//2,1),2 if x.shape[1]>1 else 1).mean((1,3))
    out.append((x+.5).clip(0,255).astype('u1').tobytes())
z=b[:20]+b''.join(out); assert len(z)==len(b),(len(z),len(b)); d=[np.abs(p[...,0]-r[...,0]).max() if l else 0 for l,(p,r) in enumerate(zip(levels(b),levels(z)))]
m=np.ones_like(a,bool); m[B]=0; v=g(o[B],5*s/2); assert v.min()>180 and np.array_equal(next(levels(z))[...,0][m],a[m]),'яма осталась'      # 191: настоящая трещина
(D/'maps').mkdir(exist_ok=True); (D/f'maps/w_{k}.tex').write_bytes(z); im=Image.new('L',(1210,600)); [im.paste(Image.fromarray(y.astype('u1')).resize((600,600)),(i*605,0)) for i,y in enumerate((t,o[B]))]; im.save(D/'pit.jpg'); print('уровень вокруг',base,'было мин',t.min(),'стало мин',round(float(o[B].min())))

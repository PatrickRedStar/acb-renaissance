"""hathair.py ВЫХОД.tex — причёска торговца под беретом (c6212d11). У игры это две почти чёрные полосы, вырезанные ступеньками: на лице они читались как следы когтей.
Волосы светлее вдвое и ровного каштанового тона, край распущен на пряди. Берет слева не меняется. Прозрачность у игры здесь — порог, поэтому на каждом мипе сохраняется занятая площадь."""
import io,os,struct,sys; sys.path.insert(0,'ai_textures')
import numpy as np, ndlite as nd
from PIL import Image
SRC='gfx/hd/c6212d11.tex'
GAIN,X0=2.15,584/1024      # столбец 583 ещё принадлежит берету
TONE=np.array([1.28,.92,.72],np.float32)      # каштановый; родной оттенок после сжатия шумит зелёными и синими пятнами
def pack(a):
    t=io.BytesIO(); w,h=a.shape[1],a.shape[0]; im=Image.fromarray(a); im=im if min(w,h)>=4 else im.resize((max(w,4),max(h,4)),Image.NEAREST); im.save(t,'DDS',pixel_format='DXT5'); return t.getvalue()[128:]
def keep_hat(b,d):
    # Возвращаем целые блоки берета после DXT5. В смешанном блоке остаются оба материала.
    assert b[:20]==d[:20] and len(b)==len(d)
    w,h,f,m=struct.unpack_from('<2I4sI',b,4); assert (w,h,f)==(1024,1024,b'DXT5')
    out=bytearray(d); pos=20
    for l in range(m):
        stride=max(1,w>>(l+2))*16; end=pos+stride*max(1,h>>(l+2)); left=(int(X0*w)>>(l+2))*16
        for j in range(pos,end,stride): out[j:j+left]=b[j:j+left]
        pos=end
    assert pos==len(out)
    return bytes(out)
def make():
    from covers import orig
    from cmpmean import dds
    b=open(SRC,'rb').read(); w,h,f,m=struct.unpack_from('<2I4sI',b,4); assert (w,h,f)==(1024,1024,b'DXT5'); a=dds(w,h,f,b[20:20+w*h]).astype(np.float32); x0=int(X0*w); c,q=a[:,x0:,:3],a[:,x0:,3]
    s=np.asarray(Image.fromarray(orig(0xc6212d11)[0][...,3].astype(np.float32)).resize((w,h),Image.BICUBIC))[:,x0:]/255
    r=np.random.default_rng(5); N=lambda *g: (lambda n: n/n.std())(nd.gaussian_filter(r.standard_normal(s.shape),g)); n=.75*N(110,4.5)+.45*N(70,2)      # пряди идут вдоль полосы; на экране точка — это 6–8 точек картинки, тоньше они пропадут
    e=nd.gaussian_filter(s,(48,7)); al=np.clip((e+.30*n*np.clip(1-np.abs(2*e-1),0,1)**.6-.5)*6+.5,0,1)
    v=(q>128).astype(np.float32); fill=lambda y,g: nd.gaussian_filter(y*v,g)/(nd.gaussian_filter(v,g)+1e-4); y=c@np.array([.3,.59,.11],np.float32); t=np.clip((nd.gaussian_filter(v,6)-.02)/.1,0,1); y=y*v+(1-v)*(fill(y,6)*t+fill(y,45)*(1-t))      # под новым краем — яркость соседних волос
    y=y*GAIN*(1+.12*n); y=y/(1+np.maximum(y-70,0)/70); o=a.copy(); o[:,x0:,:3]=y[...,None]*TONE; o[:,x0:,3]=al*255; o=o.clip(0,255)
    out=[]; cov=(o[:,x0:,3]>=128).mean(); z=o
    for l in range(m):
        p=z.copy()
        if l and p.shape[1]>8: i=int(X0*p.shape[1]); t=max(np.sort(p[:,i:,3],None)[int((1-cov)*p[:,i:,3].size)],1); p[:,i:,3]=np.clip(p[:,i:,3]*128/t,0,255)
        out.append(pack(p.round().astype(np.uint8)))
        z=(z[::2,::2]+z[1::2,::2]+z[::2,1::2]+z[1::2,1::2])/4 if min(z.shape[:2])>1 else z
    d=keep_hat(b,b[:20]+b''.join(out)); return a,dds(w,h,f,d[20:20+w*h]),d
if __name__=='__main__':
    a,o,d=make(); L=np.array([.3,.59,.11]); H=np.s_[:,int(X0*1024):]
    for t,q in (('было',a),('стало',o)): k=q[H][...,3]>=128; print(t,'яркость %.0f, занято %.2f'%(np.median((q[H][...,:3]@L)[k]),k.mean()))
    assert (a[:,:int(X0*1024)]==o[:,:int(X0*1024)]).all()
    open(sys.argv[1],'wb').write(d)

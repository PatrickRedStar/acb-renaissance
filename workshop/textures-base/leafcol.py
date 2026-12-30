"""leafcol.py ПАПКА [ключ...] — природный цвет листвы. 23.12 лист был перекрашен (build_v4.leaf: зелёный x1.19, синий x0.74), с новой цветокоррекцией это перебор.
Меняются только концы палитры у зелёных блоков DXT: индексы, прозрачность и мипы остаются как были, поэтому форма, чёткость и густота те же. Цель считается от родной картинки игры."""
import os,re,struct,sys; sys.path.insert(0,'ai_textures')
import numpy as np
from covers import orig
from cmpmean import dds
G=(os.environ.get('ACB_GAME') or os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))+'/gfx_hd/'
SAT,MUL=1.05,np.array([1.,1.12,.87])      # лист в природе (образец «листва» из палитры ColorChecker): зелёный/красный 1.24, зелёный/синий 1.6. Родные картинки с насыщенностью от .46 и так зелёные, их цвет возвращается как был
FAR=(0x0bbd550d,0x9295c956,0xdf55fd95)
def native(c):      # тот же отбор листа, что в build_v4.leaf, без размытия
    c=c[...,:3]     # orig() даёт RGBA, прозрачность проверяем отдельно
    r,g,b=c[...,0],c[...,1],c[...,2]; mx=c.max(-1); return np.clip((g-np.maximum(r,b)+7)/8,0,1)*np.clip((g-b+1)/7,0,1)*np.clip(1-((mx-c.min(-1))/np.maximum(mx,24)-.28)/.3,.15,1)
def green(c):       # зелёное на уже перекрашенной картинке; кора, цветы и сено не трогаются
    r,g,b=c[...,0],c[...,1],c[...,2]; q=np.maximum(g,24); return np.clip((g-r*.97)/(.06*q),0,1)*np.clip((g-b*1.15)/(.12*q),0,1)
def levels(b):
    w,h,f,m=struct.unpack_from('<2I4sI',b,4); q=20; bs=8 if f==b'DXT1' else 16
    for l in range(m):
        X,Y=max(w>>l,1),max(h>>l,1); n=((X+3)//4)*((Y+3)//4); yield X,Y,f,q,n,bs; q+=n*bs
def e565(v): return np.stack([(v>>11)*255/31,(v>>5&63)*255/63,(v&31)*255/31],-1)
def p565(c): c=np.clip(c,0,255); return (np.rint(c[...,0]*31/255).astype(np.uint32)<<11|np.rint(c[...,1]*63/255).astype(np.uint32)<<5|np.rint(c[...,2]*31/255).astype(np.uint32)).astype(np.uint16)
def recolor(b,t):       # t — какая доля цветности остаётся; оттенок прежний
    o=bytearray(b)
    for X,Y,f,q,n,bs in levels(b):
        assert bs==16      # в DXT1 порядок концов выбирает режим блока, здесь он бы сбился
        a=np.frombuffer(b,np.uint8,n*bs,q).reshape(n,bs).copy(); e=a[:,8:12].copy().view('<u2'); c=e565(e.astype(np.uint32)); w=green(c); g=(c@LUM)[...,None]; u=np.where(w==0,e,p565(c+(c-g)*((t-1)*w)[...,None]))
        a[:,8:12]=u.astype('<u2').view(np.uint8).reshape(n,4); o[q:q+n*bs]=a.tobytes()
    return bytes(o)
def at(b,w):        # уровень картинки шириной w
    for X,Y,f,q,n,bs in levels(b):
        if X==w: return dds(X,Y,f,b[q:q+n*bs]).astype(float)
LUM=np.array([.3,.59,.11])      # яркость картинки остаётся прежней, меняется только оттенок
def sat(q): return (q.max()-q.min())/q.max()
def mean(a,m): return (a[...,:3]*m[...,None]).sum((0,1))/m.sum()
def one(key,name,out):
    n=orig(key)[0].astype(float); b=open(G+name,'rb').read(); a=at(b,n.shape[1])
    if a is None or a.shape!=n.shape: return name,'размер не совпал'
    m=native(n)*(n[...,3]>128)*(a[...,3]>128); src,cur=mean(n,m),mean(a,m); y=src.mean(); k=np.clip((.46-sat(src))/.2,0,1); aim=src+((y+(src-y)*SAT)*MUL-src)*k; t=np.clip(next(x for x in np.linspace(1,.4,61) if x<.41 or sat(cur@LUM+(cur-cur@LUM)*x)<=sat(aim)),.4,1); r=recolor(b,t); c=at(r,n.shape[1]); new=mean(c,m)
    assert len(r)==len(b) and (c[...,3]==a[...,3]).all(),name
    keep=(n[...,3]>128)&(native(n)<.02)&(green(a[...,:3])==0); d=np.abs(c-a)[keep].max() if keep.any() else 0
    open(os.path.join(out,name),'wb').write(r); return name,'насыщенность %.2f -> %.2f (родная %.2f, цель %.2f), доля цвета %.2f, яркость %+.1f%%, чужое сдвинулось на %.0f'%(sat(cur),sat(new),sat(src),sat(aim),t,100*(new@LUM/(cur@LUM)-1),d)
if __name__=='__main__':
    out=sys.argv[1]; os.makedirs(out,exist_ok=True); L=[int(k,16) for k in sys.argv[2:]] or sorted({int(x,16) for x in re.findall(r'0x([0-9a-f]{8})',open('gfx/leaf_keys.h').read())}|set(FAR))
    for k in L:
        if k==0x28d5a6cf: continue      # на общем атласе с виноградом зелёная карнавальная маска
        for name in ['%08x.tex'%k]+(['f_%08x.tex'%k] if k in FAR else []):
            if not os.path.exists(G+name): continue
            n=orig(k)[0].astype(float); a=at(open(G+name,'rb').read(),n.shape[1])
            if a is not None and a.shape==n.shape:
                w=native(n)*(n[...,3]>128)*(a[...,3]>128)
                if w.sum()<50: continue
                s,t=mean(n,w),mean(a,w)
                if sat(t)-sat(s)<.08: continue      # эту картинку не перекрашивали
            print(*one(k,name,out),flush=True)

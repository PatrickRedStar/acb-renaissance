"""Дальние деревья: на родной картинке дерево ~80 точек, при увеличении листва превращается в мазки. Берём оттуда силуэт и цвет, а листья сажаем заново слоями. -> work_v4/leaf_<ключ>.npy (его подхватывает build_v4)"""
import sys,os,numpy as np; sys.path.insert(0,'ai_textures'); from PIL import Image,ImageFilter; from multiprocessing import Pool
os.environ.setdefault('AC','acb'); W='ai_textures/work_v4'; F=lambda i:np.asarray(i,np.float32)
def stamps(L,wd,na=36,rib=.28):      # листья: na углов, края сглажены, жилка светлее, к черешку темнее
    o=[]
    for i in range(na):
        t=2*np.pi*i/na; r=int(L/2+2); y,x=np.mgrid[-r:r+1,-r:r+1].astype(np.float32); u=(x*np.cos(t)+y*np.sin(t))/(L/2); v=(-x*np.sin(t)+y*np.cos(t))/(L/2*wd); q=np.abs(v)/np.maximum(1-u*u,1e-3)**.8; a=np.clip((1-q)*L*wd*.35+.5,0,1)*(np.abs(u)<1); s=.88+.2*u+rib*np.clip(1-np.abs(v)*2.2,0,1)-.12*np.sign(v)*np.clip(np.abs(v),0,1); o.append((a.astype(np.float32),s.astype(np.float32),r))
    return o
def grow(rgb,A,z,rects,seed,hdt):      # rects: (x0,y0,x1,y1 в долях, длина листа в точках результата, ширина, вертикальность, слоёв)
    rs=np.random.RandomState(seed); h,w=A.shape; H,X=h*z,w*z; up=lambda t,f=Image.BICUBIC:F(Image.fromarray(t.astype(np.float32)).resize((X,H),f)); a=up(A); c=np.dstack([up(rgb[...,i]) for i in range(3)]).clip(0,255)
    g=c[...,1]-np.maximum(c[...,0]*.985,c[...,2]); gr=F(Image.fromarray(((g>1.)*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(z*1.2)))/255; T=F(Image.fromarray(hdt).resize((X,H),Image.LANCZOS)); out=T[...,:3].copy(); al=np.clip((T[...,3]-110)/40,0,1); lum=c.mean(-1); lb=F(Image.fromarray(lum.clip(0,255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(z*2.5)))
    for x0,y0,x1,y1,L,wd,vert,lay in rects:
        X0,X1,Y0,Y1=int(x0*X),int(x1*X),int(y0*H),int(y1*H); m=(a[Y0:Y1,X0:X1]>=118)&(gr[Y0:Y1,X0:X1]>.45); ys,xs=np.nonzero(m); 
        if not len(ys): continue
        ys+=Y0; xs+=X0; er=F(Image.fromarray((np.pad(m,1,mode="edge")*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(L*.45)))[1:-1,1:-1]/255; sub=np.s_[Y0:Y1,X0:X1]
        base=(er>.8); al[sub]=np.where(m,np.where(base,1,0),al[sub]); out[sub]=np.where((m&base)[...,None],c[sub]*.5,out[sub]); n=int(len(ys)*lay/(L*L*wd*.62)); S=[stamps(L*k,wd) for k in (.7,.85,1,1.2)]
        for j,p in enumerate(rs.randint(0,len(ys),n)):
            f=j/n; q=S[rs.randint(4)]; ang=rs.uniform(0,36) if not vert else (27 if rs.rand()<.5 else 9)+rs.normal()*36*vert; s,sh,r=q[int(ang)%36]; y,x=ys[p]+int(rs.normal()*1.5),xs[p]+int(rs.normal()*1.5)
            if y-r<Y0 or x-r<X0 or y+r+1>Y1 or x+r+1>X1: continue
            lt=(lum[y,x]/max(lb[y,x],8))**.5; k=(.58+.62*f+rs.normal()*.1)*lt; col=c[y,x]*k*np.array([1+rs.normal()*.05,1,1+rs.normal()*.06]); R=np.s_[y-r:y+r+1,x-r:x+r+1]; out[R]+=(col*sh[...,None]-out[R])*s[...,None]; al[R]=np.maximum(al[R],s)
    return np.dstack([out.clip(0,255),al*255]).round().astype(np.uint8)
JOBS={ 0x8d5faeec:(8,[(.17,.2,.5,.44,9,.55,0,5),(.5,.03,1,.5,10,.55,0,5),(.3,.445,.5,.55,8,.55,0,5),(.16,.6,.5,.8,9,.55,0,5),(.5,.5,1,1,11,.34,.09,5),(0,.86,.5,1,5,.5,0,4)]),
       0x4ddd8375:(8,[(0,0,1,1,11,.55,0,5)]),
       0xdf55fd95:(4,[(.835,.505,.915,1,7,.34,.09,5),(.5,0,1,.49,8,.55,0,5)]), 0x0bbd550d:(4,[(.05,.55,.45,1,8,.32,.12,5),(.5,.22,.92,.49,8,.55,0,5),(.5,.06,1,.18,7,.55,0,5)]), 0x9295c956:(4,[(0,0,.52,.5,8,.42,0,5),(.52,0,1,.5,8,.42,0,5)]) }
FAR={0xdf55fd95,0x0bbd550d,0x9295c956}      # вблизи эти же атласы нужны с крупным листом (leaves.py), поэтому дальним своя копия f_<ключ>
def one(k):
    from covers import hd; z,R=JOBS[k]; o=np.load(f'{W}/in/{k:08x}.npy'); h,w=o.shape[:2]; t=hd(k); t=t[0] if isinstance(t,(list,tuple)) else t; g=F(Image.fromarray(np.asarray(t)[...,:3].astype(np.uint8)).resize((w,h),Image.BOX)); r=grow(g,F(o[...,3]),z,R,k&65535,np.asarray(t).astype(np.uint8)); np.save(f'{W}/{"far" if k in FAR else "leaf"}_{k:08x}.npy',r); return k,r.shape
if __name__=='__main__':
    with Pool(4) as P: print(P.map(one,[int(x,16) for x in sys.argv[1:]] or list(JOBS),1))

"""v5: остаток текстур -> gfx/hd/<crc уровня 0>.tex + index.bin. Крупные тона берутся у оригинала, мелочь у сети; прозрачность мипов подгоняется под родную (fixalpha)."""
import os,sys,io,struct,pickle,time,collections; os.environ["AC"]="acb"; sys.path.insert(0,"ai_textures")
from multiprocessing import Pool
import numpy as np; from PIL import Image,ImageFilter
import build_v3 as V
W,OUT,PAD,CAP="ai_textures/work_v5","gfx/hd",16,4096; M=pickle.load(open(W+"/meta.pkl","rb")); F=lambda i:np.asarray(i,np.float32); RAW=struct.pack("<I",21)
R=lambda a,S,m:np.dstack([F(Image.fromarray(a[...,i].astype(np.float32)).resize(S,m)) for i in range(a.shape[2])]) if a.ndim==3 else F(Image.fromarray(a.astype(np.float32)).resize(S,m))
def blur(a,r): return np.dstack([F(Image.fromarray(a[...,i].clip(0,255).round().astype(np.uint8)).filter(ImageFilter.GaussianBlur(r))) for i in range(a.shape[2])])
def enc(im,cc):
    if cc==RAW: return im[...,[2,1,0,3]].tobytes()
    h,w=im.shape[:2]; t=Image.fromarray(im); t=t.resize((max(w,4),max(h,4)),Image.NEAREST) if min(w,h)<4 else t; b=io.BytesIO()
    if cc==b"DXT1" and im[...,3].min()<128: im=im.copy()
    (t if cc==b"DXT5" else t.convert("RGB") if im[...,3].min()>=128 else t).save(b,"DDS",pixel_format=cc.decode()); return b.getvalue()[128:]
def pk(xy,f,lim=9):      # как V.pack_n, но пустые поля развёртки (вектор длиннее 1) остаются как были, а не подтягиваются к середине
    L=np.sqrt((xy**2).sum(-1)); xy=(xy*np.minimum(1,lim/np.maximum(L,1e-6))[...,None]).clip(-1,1); q=lambda t:((t+1)*127.5).clip(0,255).round().astype(np.uint8); x,y,z=q(xy[...,0]),q(xy[...,1]),q(np.sqrt((1-(xy**2).sum(-1)).clip(0))); o=np.full_like(x,255)
    return np.dstack([o,y,y,x] if f==5 else [x,y,z,o])
def make(k):
    p=f"{OUT}/{k:08x}.tex"
    if os.path.exists(p): return k,1
    n,w,h,f,mp,kd=M[k][:6]; q=f"{W}/o_rgb_x/{k:08x}.png"; q=q if os.path.exists(q) else f"{W}/o_rgb/{k:08x}.png"
    if not os.path.exists(q): return k,-1
    z=min(2 if kd=="ui" and mp==1 else 4,CAP//max(w,h))      # интерфейс рисован под 720p и без мипов: на 1440p вдвое = точка в точку, вчетверо рябит
    if z<2: return k,-2
    o=np.load(f"{W}/in/{k:08x}.npy"); md="edge" if kd=="ui" and min(w,h)>=PAD else "wrap"; pd=lambda t:np.pad(t,[(PAD,PAD),(PAD,PAD)]+[(0,0)]*(t.ndim-2),md); S=(z*(w+2*PAD),z*(h+2*PAD)); cut=np.s_[z*PAD:-z*PAD,z*PAD:-z*PAD]
    u=F(Image.open(q).convert("RGB")); src=F(pd(o[...,:3])); dn=R(u,src.shape[1::-1],Image.BOX); up=u if z==4 else R(u,S,Image.LANCZOS); d=blur(src,2 if kd=="ui" else 3)-blur(dn,2 if kd=="ui" else 3); d=d+.5*(src-dn-d); c=(up+R(d,S,Image.BICUBIC)).clip(0,255)[cut]
    if kd=="nrm":
        xy=c[...,:2]/127.5-1; e=(xy**2).sum(-1)>1; v=o[...,:2].reshape(-1,2)/127.5-1; g=v[(v**2).sum(-1)<=1]; mu=g.mean(0) if len(g) else 0; im=pk(np.where(e[...,None],xy,mu+(xy-mu)*V.RELIEF),f,np.where(e,9,.97))
    else:
        a=o[...,3].astype(np.float32); qa=f"{W}/o_alp/{k:08x}.png"
        if a.std()<1.5: al=np.full(c.shape[:2],round(float(a.mean())),np.float32)
        elif os.path.exists(qa): ua=F(Image.open(qa).convert("L")); sa=F(pd(a)); al=(R(ua,S,Image.LANCZOS)+R(sa-R(ua,sa.shape[::-1],Image.BOX),S,Image.BICUBIC)).clip(0,255)[cut]
        else: al=R(F(pd(a)),S,Image.BICUBIC).clip(0,255)[cut]
        if f==3: al=np.where(al>=128,255,0)
        im=np.dstack([c,al]).round().astype(np.uint8)
    cc=RAW if f==0 else b"DXT1" if f in (2,3) else b"DXT5"; N=max(im.shape[:2]).bit_length() if mp>1 else 1; ms=[]; pm=im.astype(np.float32); soft=kd=="ui" and im[...,3].min()<250; pm[...,:3]*=(pm[...,3:]/255 if soft else 1)
    if f==2: im=im.copy(); im[...,3]=255
    for l in range(N):
        X,Y=max(im.shape[1]>>l,1),max(im.shape[0]>>l,1)
        if l==0: a=im
        else:
            t=R(pm,(X,Y),Image.BOX); t[...,:3]=np.where(t[...,3:]>1,t[...,:3]*255/np.maximum(t[...,3:],1),R(im.astype(np.float32),(X,Y),Image.BOX)[...,:3]) if soft else t[...,:3]; a=t.clip(0,255).round().astype(np.uint8)
            if kd=="nrm": a=pk(V.unpack_n(a,f),f)
            if f==3: a[...,3]=np.where(a[...,3]>=128,255,0)
            if f==2: a[...,3]=255
        ms.append(enc(a,cc))
    b=b"HD01"+struct.pack("<2I4sI",im.shape[1],im.shape[0],cc,len(ms))+b"".join(ms); open(p+".tmp","wb").write(b); os.replace(p+".tmp",p); return k,len(b)
def index():
    ix=dict(struct.iter_unpack("<2I",open(OUT+"/index.bin","rb").read())); n=len(ix); [ix.setdefault(k,k) for k in M if os.path.exists(f"{OUT}/{k:08x}.tex")]
    open(OUT+"/index.tmp","wb").write(b"".join(struct.pack("<2I",*q) for q in sorted(ix.items()))); os.replace(OUT+"/index.tmp",OUT+"/index.bin"); print("ключей было",n,"стало",len(ix),flush=True)
if __name__=="__main__":      # идёт следом за up_v5.py, пока тот жив; python build_v5.py [процессов]
    os.nice(19); t=time.time(); seen=set(); c=collections.Counter(); last=False
    with Pool(int(sys.argv[1]) if len(sys.argv)>1 else 4,maxtasksperchild=40) as P:
        while True:
            live=os.system("pgrep -f '^python3 ai_textures/up_v5.py' >/dev/null")==0; have=set(os.listdir(W+"/o_rgb")); al=set(os.listdir(W+"/alp")); oa=set(os.listdir(W+"/o_alp"))
            ks=[k for k in M if k not in seen and f"{k:08x}.png" in have and (not live or f"{k:08x}.png" not in al or f"{k:08x}.png" in oa)]; seen|=set(ks)
            for k,x in P.imap_unordered(make,ks,2): c["готово" if x>0 else "велика" if x==-2 else "нет"]+=1; c["байт"]+=max(x,0)
            if ks: print(f"{time.time()-t:.0f} с",dict(c),flush=True)
            if not live and not ks: break
            time.sleep(5)
    index()

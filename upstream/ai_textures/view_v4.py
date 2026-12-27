"""Лист: слева оригинал, справа новая (поверх серого, вырезка по альфе). view_v4.py regex out.jpg [x y доля]"""
import sys,os,io,re,pickle,struct; sys.path.insert(0,"ai_textures"); import numpy as np; from PIL import Image
from repack import dds
m=pickle.load(open("ai_textures/work_v4/meta.pkl","rb")); fr=[float(v) for v in sys.argv[3:6]] or [0,0,1]
ks=[k for k,v in m.items() if re.search(sys.argv[1],v[0],re.I) and os.path.exists(f"gfx/hd/{k:08x}.tex")][:12]; C=520; col=3 if len(ks)>4 else 2; o=Image.new("RGB",(col*2*C//(1 if col==2 else 2)*1,((len(ks)+col-1)//col)*(C if col==2 else C//2)),(120,130,150)); s=C if col==2 else C//2
def cell(i,a):
    w,h=i.size; q=min(w,h)*fr[2]; b=(w*fr[0],h*fr[1],w*fr[0]+q,h*fr[1]+q); i=i.crop(tuple(int(t) for t in b)).resize((s-4,s-4),Image.LANCZOS if i.width>s else Image.BICUBIC); return i,(i.getchannel("A").point(lambda t:255 if t>=128 else 0) if a else None)
for n,k in enumerate(ks):
    v=m[k]; a=np.load(f"ai_textures/work_v4/in/{k:08x}.npy"); b=open(f"gfx/hd/{k:08x}.tex","rb").read(); w,h,f,mp=struct.unpack_from("<2I4sI",b,4); im=Image.open(io.BytesIO(dds(w,h,mp,f,b[20:]))).convert("RGBA"); x,y=(n%col)*2*s,(n//col)*s
    for j,i in enumerate((Image.fromarray(a),im)): c,mk=cell(i,v[5]=="veg"); o.paste(c.convert("RGB"),(x+j*s,y),mk)
    print(v[0],v[1],v[2],"->",w,h,f,mp)
o.save(sys.argv[2],quality=93)

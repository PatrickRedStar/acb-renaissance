"""Ровные светлые соломины в текстурах сена -> gfx/straw_uv.h: по 6 отрезков (u0,v0,u1,v1) на текстуру, для отдельных торчащих соломинок."""
import sys,numpy as np; sys.path.insert(0,"ai_textures")
from covers import hd; from PIL import Image,ImageDraw
K=[0xc7f31236,0x464f1673,0x78102db4,0xa04336a9,0x1131b5bd]; rg=np.random.default_rng(3); o=["/* сделано ai_textures/straws.py */","static const float STRAW[5][6][4] = {"]; sh=Image.new("RGB",(2500,500))
for j,k in enumerate(K):
    a=next(x for x in hd(k) if max(x.shape[:2])<=1024).astype(np.float32); h,w=a.shape[:2]; g=a[...,:3].mean(-1); al=a[...,3] if a.shape[2]>3 else np.full((h,w),255.); n=400000; L=.11*w
    x,y,t=rg.uniform(.02*w,.98*w,n),rg.uniform(.02*h,.98*h,n),rg.uniform(0,np.pi,n); dx,dy=np.cos(t),np.sin(t); ok=(x+dx*L>8)&(x+dx*L<w-8)&(y+dy*L<h-8); x,y,dx,dy=x[ok],y[ok],dx[ok],dy[ok]; s=np.linspace(0,L,24)[:,None]; S=lambda im,q:im[(y+dy*s+dx*q).round().astype(int).clip(0,h-1),(x+dx*s-dy*q).round().astype(int).clip(0,w-1)]
    c=np.stack([S(g,q) for q in (-1.5,0,1.5)]); m=c.mean(0); A=np.min([S(al,q).min(0) for q in (-3,0,3)],0); av=np.median(g); sc=-2.2*m.std(0)-1.2*np.abs(np.diff(m,axis=0)).mean(0)-(A<200)*999; got=[]
    for q_ in (1.0,1.06,1.12,1.18,1.24,.94):      # шесть тонов вокруг среднего: самые светлые отрезки белёсые и на стогу выглядят серыми
      for i in np.argsort(-(sc-3*np.abs(m.mean(0)-av*q_))):
        p=np.array([x[i]+dx[i]*L/2,y[i]+dy[i]*L/2])
        if all(np.hypot(*(p-q[4]))>.05*w for q in got): got.append((x[i],y[i],x[i]+dx[i]*L,y[i]+dy[i]*L,p,m.mean(0)[i])); break
    im=Image.fromarray(a[...,:3].clip(0,255).astype(np.uint8)); D=ImageDraw.Draw(im); [D.line([tuple(q[:2]),tuple(q[2:4])],fill=(255,0,0),width=2) for q in got]; sh.paste(im.resize((500,500)),(500*j,0)); print(hex(k),w,h,[round(float(q[5])) for q in got],"средняя яркость",round(float(g.mean())))
    o.append("    { "+", ".join("{ %.4ff, %.4ff, %.4ff, %.4ff }"%(q[0]/w,q[1]/h,q[2]/w,q[3]/h) for q in got)+" },")
open("gfx/straw_uv.h","w").write("\n".join(o)+"\n};\n"); sh.save("/tmp/acb-graphics-lab/straws.png")

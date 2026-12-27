"""grassedge.py ВЫХОД.jpg — край травы у дороги: травинки считает код модуля (gfx/blade.h через gfx/bladetest.c), рисунок условный. Слева прежняя форма, справа новая"""
import sys,subprocess,numpy as np; from PIL import Image,ImageDraw,ImageFilter
S='/tmp/acb-graphics-lab'; subprocess.run(['gcc','-w','-O1','-o',S+'/bladetest','gfx/bladetest.c','-lm'],check=True); W,H=1000,760; Q=2; eye=np.array([.9,-.6,1.55]); p=np.radians(-24); fw=np.array([0,np.cos(p),np.sin(p)]); rt=np.array([1.,0,0]); up=np.cross(rt,fw); f=.95*W
def pr(P): d=P-eye; z=d@fw; return np.stack([(W/2+d@rt/z*f)*Q,(H/2-d@up/z*f)*Q],-1),z
rng=np.random.default_rng(2); X,Y=np.meshgrid((np.arange(W)+.5-W/2)/f,(H/2-np.arange(H)-.5)/f); D=fw+X[...,None]*rt+Y[...,None]*up; t=np.where(D[...,2]<-1e-3,-eye[2]/np.minimum(D[...,2],-1e-3),1e3); gx,gy=eye[0]+D[...,0]*t,eye[1]+D[...,1]*t
g=np.clip(.5+(-gx+.15*np.sin(gy*.7))*1.1,0,1); n=np.asarray(Image.fromarray(rng.integers(90,165,(H//2,W//2),np.uint8)).resize((W,H),Image.BICUBIC),float)/128; sand=np.array([.62,.52,.38]); soil=np.array([.20,.22,.10]); G=(sand*(1-g[...,None])+soil*g[...,None])*n[...,None]; G[D[...,2]>-.02]=(.55,.65,.78); R=[]
for nw in (0,1):
    B=np.array([[float(q) for q in l.split()] for l in subprocess.run([S+'/bladetest',str(nw),'.24',sys.argv[2] if len(sys.argv)>2 else '420'],capture_output=True,text=True).stdout.splitlines()]); im=Image.fromarray((np.clip(G,0,1)*255).astype(np.uint8)).resize((W*Q,H*Q),Image.BICUBIC); dr=ImageDraw.Draw(im); B=B[np.argsort(-B[:,1])]
    for x,y,h,ln,br,root,mid,dry,a1,a2 in B:
        w=.0045; dx,dy=np.sin(a1)*w,np.cos(a1)*w; lx,ly=np.sin(a2)*ln,np.cos(a2)*ln; V=[]
        for fr,sd in ((0,-1),(0,1),(.55,-.75),(.55,.75),(1,0)): V.append([x+dx*sd+lx*fr*fr,y+dy*sd+ly*fr*fr,h*fr*(1-.12*fr)])
        s,z=pr(np.array(V)); 
        if z.min()<.3: continue
        def col(k,d): c=np.array([.46,.52,.20])*br*k; c=c*np.array([1+.22*d,1-.04*d,1-.40*d]) if dry else c; return tuple(int(v) for v in np.clip(c*255,0,255))
        dr.polygon([tuple(s[0]),tuple(s[1]),tuple(s[3]),tuple(s[2])],fill=col((root+mid)/2,.2)); dr.polygon([tuple(s[2]),tuple(s[3]),tuple(s[4])],fill=col((mid+1)/2,.75))
    print('стало' if nw else 'было ','травинок',len(B),'средний рост см %.1f'%(B[:,2].mean()*100)); R.append(np.asarray(im.resize((W,H),Image.LANCZOS)))
Image.fromarray(np.concatenate(R,1)).save(sys.argv[1],quality=91)

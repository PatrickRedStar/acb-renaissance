"""pots.bin -> gfx/pottest.c -> картинка: сверху как в игре, снизу новое. pottest.py [номера сеток]"""
import sys,os,struct,subprocess,numpy as np; sys.path.insert(0,'ai_textures')
from plants_read import read
from hairalpha import hd0
import potview as V
from PIL import Image
S='/tmp/acb-graphics-lab/'; M,E=read(S+'pots.bin'); T=np.asarray(hd0(0x7e5df3fd)[0]).round().clip(0,255); r=subprocess.run(f'clang -O2 -msse2 -Wall -Wno-unused -fsanitize=address,undefined -o {S}pottest gfx/pottest.c',shell=True,capture_output=True,text=True); print(r.stderr[:1500])
VT=np.dtype([('p','<i2',4),('n','u1',4),('t','u1',4),('c','u1',4),('uv','<i2',2)]); o=Image.new('RGB',(1680,1700)); c=0
def parts(P,I):
    k={}; w=np.array([k.setdefault(tuple(q),len(k)) for q in P.tolist()]); par=list(range(len(k)))
    def f(a):
        while par[a]!=a: par[a]=par[par[a]]; a=par[a]
        return a
    for t in w[I]: par[f(t[0])]=f(t[1]); par[f(t[1])]=f(t[2])
    return np.array([f(a) for a in w[I][:,0]])
def shade(v,I,ang,W=420,fit=None):      # свет по нормалям точек и цвет вершин
    P=v['p'][:,:3].astype(float); N=(v['n'][:,:3].astype(float)-127)/127; UV=v['uv'].astype(float)/2048; return V.draw2(P,I,UV,N,v['c'][:,0].astype(float)/255,T,ang,W,fit=fit)
if __name__=="__main__":
  pass
for i in [int(x) for x in sys.argv[1:]] or [4,2]:
    m=M[i]; v0=np.frombuffer(m['s0'].tobytes(),VT); mi=0; open(S+'pot.in','wb').write(struct.pack('<3i',m['nv'],m['n'],0)+m['s0'].tobytes()+m['s1'].tobytes()+m['ix'].astype('<u2').tobytes()); r=subprocess.run([S+'pottest',S+'pot.in',S+'pot.out'],capture_output=True,text=True,env={**os.environ,'ASAN_OPTIONS':'detect_leaks=0'}); print(i,r.stdout.strip(),r.stderr[:600])
    b=open(S+'pot.out','rb').read(); nv,n=struct.unpack_from('<2i',b); v1=np.frombuffer(b,VT,nv,8); I1=np.frombuffer(b,'<u2',n*3,8+nv*28).reshape(-1,3).astype(int); cp=parts(v0['p'][:,:3],m['ix']); P0=v0['p'][:,:3].astype(float)
    for k in np.unique(cp):
        J=m['ix'][cp==k]
        if len(J)<30 or c==8: continue
        vs=np.unique(J); lo,hi=P0[vs].min(0),P0[vs].max(0); e=(hi-lo)*.12; ce=v1['p'][I1][:,:,:3].mean(1); near=((ce>lo-e)&(ce<hi+e)).all(1); fit=((lo+hi)/2,(hi-lo).max()*.62); y=c//4*840; x=c%4*420; o.paste(shade(v0,J,.9 if c<2 else 2.3,fit=fit),(x,y)); o.paste(shade(v1,I1[near],.9 if c<2 else 2.3,fit=fit),(x,y+420)); c+=1
o.save(S+'pots3.jpg',quality=92)

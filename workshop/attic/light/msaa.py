"""One-pixel line on outlines: colour averaged over 4 samples, depth from the first one, as the game's own smoothing gives them."""
import scene,inspect
src=inspect.getsource(scene.raster).replace('sx=(q[...,0]/w/TX+1)*W/2;sy=(1-q[...,1]/w/TY)*H/2','sx=(q[...,0]/w/TX+1)*W/2-OFF[0];sy=(1-q[...,1]/w/TY)*H/2-OFF[1]')
scene.OFF=(0,0);exec(src,scene.__dict__)
from hero_run import *
exec(open(sys.argv[1]).read())
J0=(A/'giapply.hlsl').read_text();import importlib.util
sp=importlib.util.spec_from_file_location('sa',R/'next/shade/apply.py');sa=importlib.util.module_from_spec(sp);sp.loader.exec_module(sa)
JT=sa.swap(J0,sa.JOIN)
FIX=(' float l = dot(c.xyz, float3(.3, .59, .11)), o = a.x*',''' float2 best = 9;
    [unroll] for (int e = 0; e < 4; e++) { float2 u = uv + (e < 2 ? float2(e*2 - 1, 0) : float2(0, e*2 - 5))*T.zw; float2 p = tex2Dlod(A, float4(u, 0, 0)).xy; float3 g = tex2Dlod(C, float4(u, 0, 0)).xyz - c.xyz; float k = dot(g, g), far = step(.03*min(p.y, a.y) + .03, abs(p.y - a.y)); if (far > .5) { if (k < best.y) { best.y = k; b0 = p; } } else best.x = min(best.x, k); }
    if (best.y < best.x) a = b0; float l = dot(c.xyz, float3(.3, .59, .11)), o = a.x*''')
JF=sa.swap(JT,[FIX,('float2 a = tex2Dlod(A, float4(uv, 0, 0)).xy;','float2 a = tex2Dlod(A, float4(uv, 0, 0)).xy, b0 = a;')])
S4=[(-2,-6),(6,-2),(-6,2),(2,6)];cs=[];ss=[]
def colour(s):
    y,z=s.world[...,1],s.world[...,2];c=s.base()*.0+np.array([.40,.37,.35]);c[y>5]=(.62,.47,.37);c[(y<-5.7)&(z>.012)&(s.z<6)]=(.3,.05,.04);c[(y>-3.45)&(y<-2.9)]=(.5,.46,.44);return c.astype('f4')
for o in S4:
    scene.OFF=(o[0]/16,o[1]/16);ss.append(hero());cs.append(colour(ss[-1]))
s=ss[0];c=np.mean(cs,0).astype('f4');sc=s
x0,y0,x1,y1=[int(v) for v in np.load(OUT/'hero.npz')['w']];w=(x0-60,y0-120,x1+40,y1);cr=Crop(s,*w)
def jn(code,a):
    H,W=c.shape[:2];q=c.reshape(H//4,4,W//4,4,3).mean((1,3))**2;q=np.concatenate([q,s.z[::4,::4,None]],-1);e=np.zeros((H//2,W//2,4));e[...,3]=s.z[::2,::2];z4=np.concatenate([c,c[...,:1]],-1)
    return cr.go(code,{3:(1.2,1.8,45,1/90),4:(4.5,.95,2,1.2),5:(2/W,2/H,0,0)},{0:s.tex(a),1:s.tex(z4),2:s.tex(e),3:s.tex(q,True)},z4)[...,:3]
# what the picture would be if every sample were shaded on its own surface
def ideal(code):
    out=0
    for si,ci in zip(ss,cs):
        a=shade(Crop(si,*w),code,kn(si),ci);H,W=ci.shape[:2];q=ci.reshape(H//4,4,W//4,4,3).mean((1,3))**2;q=np.concatenate([q,si.z[::4,::4,None]],-1);e=np.zeros((H//2,W//2,4));e[...,3]=si.z[::2,::2];z4=np.concatenate([ci,ci[...,:1]],-1)
        out=out+Crop(si,*w).go(hlsl(JT),{3:(1.2,1.8,45,1/90),4:(4.5,.95,2,1.2),5:(2/W,2/H,0,0)},{0:si.tex(a),1:si.tex(z4),2:si.tex(e),3:si.tex(q,True)},z4)[...,:3]
    return out/4
ims={}
cur,new=hlsl(CAND['cur']),hlsl(CAND['f20'])
a=shade(cr,cur,kn(s),c);ims['cur']=jn(hlsl(JT),a);a=shade(cr,new,kn(s),c);ims['corner']=jn(hlsl(JT),a);ims['corner+join']=jn(hlsl(JF),a);ims['ideal']=I=ideal(new)
ed=np.zeros(s.z.shape,bool);dz=abs(np.diff(s.z,axis=0))>.15;ed[1:]|=dz;ed[:-1]|=dz;dz=abs(np.diff(s.z,axis=1))>.15;ed[:,1:]|=dz;ed[:,:-1]|=dz
win=np.zeros_like(ed);win[cr.w]=1;L=lambda x:x@np.array([.3,.59,.11])
for n,x in ims.items():
    d=(L(x)-L(I))[ed&win];print('%-12s outline pixels %d: mean error %.4f, pale (>.04) %.3f, dark (<-.04) %.3f'%(n,d.size,d.mean(),(d>.04).mean(),(d<-.04).mean()))
    d=(L(x)-L(I))[win&~ed];print('%-12s other pixels: mean %.4f max %.3f'%('',d.mean(),abs(d).max()))
from hero_run import cand
z=[x[cr.w][60:340,20:300] for x in ims.values()];o=show(np.concatenate(z,1));o.resize((o.width*2,o.height*2),0).save(OUT/'msaa.png')

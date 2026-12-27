"""lampview.py ВЫХОД.jpg [кадров] — короткая тень от фонаря (gfx/ao/lamp.hlsl) настоящим байткодом на процессоре. Двор придуман: земля, стена, фонарь, человек из цилиндров, камни, ящик, трава. Слева без тени, посередине усреднено по кадрам, как сглаживание по времени, справа один кадр.
STAND=папка — тот же двор 2560x1440 для стенда (strandtest.sh -DLIGHTT=9.f,9.f -DLTK=0 -DLAMPT=1), CMP=папка — сверить его lt_o.raw с расчётом"""
import sys,os,re,struct,numpy as np; os.nice(15); sys.path.insert(0,'ai_textures'); from ps3 import run; from PIL import Image
def words(n): t=open('gfx/ao_sh.h').read(); d=[int(x,16) for x in re.findall(r'0x[0-9a-fA-F]+',re.search(r'%s\[\] = \{([^}]*)\}'%n,t).group(1))]; return struct.pack('<%dI'%len(d),*d)
ST,CM=os.environ.get('STAND'),os.environ.get('CMP'); W,H=(2560,1440) if ST or CM else (720,405); Ty=.60; Tx=1.; eye=np.array([0,-4.2,1.75]); pit=np.radians(-14); fw=np.array([0,np.cos(pit),np.sin(pit)]); rt=np.array([1,0,0.]); up=np.cross(rt,fw)
X,Y=np.meshgrid((np.arange(W)+.5)/W*2-1,1-(np.arange(H)+.5)/H*2); D=fw+X[...,None]*Tx*rt+Y[...,None]*Ty*up      # D·fw=1: параметр луча и есть глубина
z=np.full((H,W),1e3); al=np.zeros((H,W,3)); N=np.zeros((H,W,3))
def hit(t,k,n,c):
    global z; q=k&(t>.05)&(t<z); z=np.where(q,t,z); al[q]=c; N[q]=(n if n.ndim==1 else n[q])
def plane(n,d,c,box=None):
    n=np.array(n,float); t=(d-eye@n)/np.where(abs(D@n)<1e-9,1e-9,D@n); p=eye+D*t[...,None]; k=np.ones_like(t,bool)
    if box: k=(p[...,0]>=box[0])&(p[...,0]<=box[1])&(p[...,1]>=box[2])&(p[...,1]<=box[3])&(p[...,2]>=box[4])&(p[...,2]<=box[5])
    hit(t,k,n,c)
def ball(c,r,col,s=(1,1,1)):
    s=np.array(s,float); o=(eye-np.array(c))/s; d=D/s; A=(d*d).sum(-1); B=(d@o); C=o@o-r*r; q=B*B-A*C; t=(-B-np.sqrt(np.maximum(q,0)))/A; n=(o+d*t[...,None])/s; n/=np.linalg.norm(n,axis=-1,keepdims=True); hit(t,q>0,n,col)
def cyl(x,y,r,z0,z1,col):
    o=eye[:2]-np.array([x,y]); A=(D[...,:2]**2).sum(-1); B=D[...,:2]@o; C=o@o-r*r; q=B*B-A*C; t=(-B-np.sqrt(np.maximum(q,0)))/A; p=eye+D*t[...,None]; n=np.concatenate([(p[...,:2]-[x,y])/r,np.zeros((H,W,1))],-1); hit(t,(q>0)&(p[...,2]>z0)&(p[...,2]<z1),n,col)
def yard():
    plane((0,0,1),0,(.50,.42,.31)); plane((0,-1,0),-3.2,(.55,.48,.40),(-9,1.2,-9,9,0,4))
    for x,y in ((-.12,0),(.10,.12)): cyl(x,y,.075,.05,.85,(.22,.18,.15)); ball((x,y-.06,.05),.12,(.10,.08,.07),(.6,1.1,.55))
    cyl(0,.06,.21,.8,1.45,(.35,.12,.10)); ball((0,.06,1.62),.13,(.45,.33,.26))
    for x,y,r in ((-1.3,.8,.16),(-1.05,.55,.10),(-1.55,.45,.12),(1.3,.4,.09),(.9,-.8,.05),(-.7,-.9,.04),(1.6,-.3,.06)): ball((x,y,r*.35),r,(.55,.52,.47),(1.2,1,.7))
    bx=(1.7,2.4,1.2,1.9,0,.7); plane((0,-1,0),-1.2,(.36,.25,.15),bx); plane((-1,0,0),-1.7,(.36,.25,.15),bx); plane((0,0,1),.7,(.40,.28,.17),bx)
    rng=np.random.default_rng(3)
    for i in range(60):      # травинки: тонкие, наклонные, у левого края — тень на них не должна рябить
        x,y=-2.6+rng.uniform(0,1.1),-.9+rng.uniform(0,1.3); h=rng.uniform(.12,.3); a=rng.uniform(0,6.3); n=np.array([np.cos(a),np.sin(a),rng.uniform(-.2,.2)]); n/=np.linalg.norm(n); t=((np.array([x,y,0])-eye)@n)/np.where(abs(D@n)<1e-9,1e-9,D@n); q=eye+D*t[...,None]-[x,y,0]; w=np.cross(n,[0,0,1.]); w/=np.linalg.norm(w); hit(t,(q[...,2]>0)&(q[...,2]<h)&(abs(q@w)<.012*(1-q[...,2]/h)),n*np.sign(-(eye-[x,y,0])@n or 1)*-1,(.16,.26,.08))
if not CM: yard()
p=eye+D*z[...,None]; Pp=(1.0001,-.1); T=np.array([Tx,Ty,1/W,1/H],np.float32); dep=(Pp[0]+Pp[1]/z).astype(np.float32)[...,None]; vw=lambda v:np.array([v@rt,v@up,v@fw]); uv=np.zeros((H,W,4),np.float32); uv[...,0]=(np.arange(W)+.5)/W; uv[...,1]=((np.arange(H)+.5)/H)[:,None]; vp=np.zeros((H,W,4),np.float32); vp[...,0]=np.arange(W); vp[...,1]=np.arange(H)[:,None]
LS=float(re.search(r'#define LAMPS ([\d.]+)f',open('gfx/lamp.h').read()).group(1)); LP=np.array([-1.9,2.6,2.35]); R2=36.; K=1/20.; LC=np.array([1.7,1.15,.62]); AM=.17; lum=lambda c:.3*c[0]+.59*c[1]+.11*c[2]
l=LP-p; d2=(l*l).sum(-1); i=np.clip((R2-d2)*K,0,1)*np.clip((N*l).sum(-1)/np.sqrt(d2),0,1); c=np.clip(al*(np.array([.15,.17,.22])+LC*i[...,None]),0,1).astype(np.float32)
def pas(j,u):
    o=run(words('LtLs'),{('TEXCOORD',0):uv,'VPOS':vp},{0:(*Pp,0,0),1:T,4:(*vw(LP-eye),R2),5:(*vw(np.array([0,0,1.])),u),6:(j,0,0,K),7:(0,0,0,0),8:(0,lum(LC),AM,0),9:(0,0,0,0)},{0:(dep,'point')},uv.shape[:2])[...,:3]; assert np.isfinite(o).all() and o.min()>=0 and o.max()<=1.00001; return o
c8=np.fromfile(CM+'/lt_c.raw',np.uint8).reshape(H,W,4)[...,2::-1] if CM else (c*255+.5).astype(np.uint8)
if CM: dep=np.fromfile(CM+'/lt_z.raw',np.float32).reshape(H,W,1); Y0,Y1,X0,X1=600,1120,240,2200; uv=uv[Y0:Y1,X0:X1]; vp=vp[Y0:Y1,X0:X1]
if ST:
    b=np.full((H,W,4),255,np.uint8); b[...,:3]=c8[...,::-1]; b.tofile(ST+'/lt_c.raw'); dep[...,0].astype(np.float32).tofile(ST+'/lt_z.raw')
    M=[np.r_[rt/Tx,-rt@eye/Tx],np.r_[up/Ty,-up@eye/Ty],np.r_[fw,-fw@eye]]; np.concatenate(M+[np.r_[LP,R2],np.r_[LC,K],[0,0,0,0],[1,1],[AM,0]]).astype(np.float32).tofile(ST+'/lt_l.raw'); print('двор записан'); sys.exit()
if CM:
    g=np.fromfile(CM+'/lt_o.raw',np.uint8).reshape(H,W,4)[...,2::-1].astype(int); k=np.ones((H,W),bool); k[Y0:Y1,X0:X1]=0; assert (abs(g-c8)[k]<=1).mean()>.995,'тень за пределами участка'; Image.fromarray(np.concatenate([c8,g.astype(np.uint8)],1)[::2,::2]).save(sys.argv[1],quality=93); g=g[Y0:Y1,X0:X1]; c8=c8[Y0:Y1,X0:X1]; H,W=g.shape[:2]; m=pas((int(os.environ.get('FR',111))&63)*.618034%1,LS*(1-.97**120)); e=abs(g-c8*m).max(-1); q=(m[...,0]<.97).mean()*100; B=lambda x:x.reshape(H//8,8,W//8,8,3).mean((1,3)); eb=abs(B(g.astype(float))-B(c8*m)).max(-1)      # точка на краю тени решается шумом, и округление видеокарты её переключает: настоящая ошибка видна в среднем по квадрату 8x8
    ok=(eb>3).mean()<1e-3 and eb.mean()<.2 and q>.3; print('тень фонаря: видеокарта против расчёта: точек с разницей больше 2 из 255 %.3f%%, в квадратах 8x8 средняя %.3f, наибольшая %.1f, больше 3 у %.3f%%; затронуто %.2f%%, темнее всего %.2f -> %s'%((e>2.5).mean()*100,eb.mean(),eb.max(),(eb>3).mean()*100,q,m.min(),'дожили' if ok else 'провал')); sys.exit(not ok)
n=int(sys.argv[2]) if len(sys.argv)>2 else 10; F=[pas(f*.618034%1,LS) for f in range(n)]; m=sum(F)/n; print('темнее всего %.2f, затронуто %.1f%% кадра'%(m.min(),(m[...,0]<.97).mean()*100)); Image.fromarray((np.concatenate([c,c*m,c*F[0]],1)*255).astype(np.uint8)).save(sys.argv[1],quality=93)

"""fadeview.py ВЫХОД.png КАДР.jpg — как выглядит растворяющаяся листва: листья из атласа игры поверх настоящего кадра, 4 подвыборки на точку, глубина из первой, затем шейдер сглаживания gfx/ao/taa.hlsl настоящим байткодом, 6 кадров подряд. Строки: как было (прежний узор, TaP) и как стало (новый узор, TaN). Столбцы: видно на 12, 35, 60, 85 %"""
import sys,os,re,struct,numpy as np; sys.path.insert(0,'ai_textures'); from ps3 import run; from PIL import Image
def words(n): t=open('gfx/ao_sh.h').read(); d=[int(x,16) for x in re.findall(r'0x[0-9a-fA-F]+',re.search(r'%s\[\] = \{([^}]*)\}'%n,t).group(1))]; return struct.pack('<%dI'%len(d),*d)
fr=lambda x:x-np.floor(x); W,H=300,260; SM=[(-.125,-.375),(.375,-.125),(-.375,.125),(.125,.375)]; bg=np.asarray(Image.open(sys.argv[2]).convert('RGB'),np.float32)/255; x0,y0=[int(v) for v in os.environ.get('AT','1500,60').split(',')]; bg=bg[y0:y0+H,x0:x0+W]
rng=np.random.default_rng(1); Y,X=np.mgrid[:H,:W].astype(float)
def leaf(px,py):      # маска и цвет листьев: крупные овалы с прожилкой, как в полуметре от глаза
    m=np.zeros_like(px,bool); c=np.zeros(px.shape+(3,)); r=np.random.default_rng(2)
    for _ in range(9):
        cx,cy,a,L,B=r.uniform(20,W-20),r.uniform(20,H-20),r.uniform(0,3.14),r.uniform(45,80),r.uniform(16,26); u=(px-cx)*np.cos(a)+(py-cy)*np.sin(a); v=-(px-cx)*np.sin(a)+(py-cy)*np.cos(a); q=(u/L)**2+(v/B/(1-.35*np.clip(u/L,-1,1)))**2<1; m|=q; c[q]=np.array([.16,.24,.11])*(1+.5*(abs(v[q])<1.2)[:,None]+.15*np.sin(u[q]*.5+abs(v[q])*.8)[:,None])
    return m,c
def frame(F,j,new):
    col=np.zeros((H,W,3)); d0=None
    for i,(sx,sy) in enumerate(SM):
        px,py=X+sx,Y+sy; m,c=leaf(px,py)
        if new: n=fr(fr(fr(np.floor(px+.5)*.06711056+np.floor(py+.5)*.00583715+j)*52.9829189)+fr(py+.5))
        else: n=fr(fr(px*.06711056+py*.00583715+j)*52.9829189)
        k=m&(n<=F); col+=np.where(k[...,None],c,bg)/4
        if i==0: d0=np.where(k,1.0,30.)
    return col.astype(np.float32),(1.0001-.1/d0).astype(np.float32)
def taa(F,new,N=6):
    uv=np.zeros((H,W,4),np.float32); uv[...,0]=(X+.5)/W; uv[...,1]=(Y+.5)/H; hist=np.zeros((H,W,4),np.float32); T=(.2,.2*H/W,1/W,1/H); I=[(1,0,0,0),(0,1,0,0),(0,0,1,0)]
    for f in range(N):
        c,z=frame(F,fr(f*.618034),new); con={0:(1.0001,-.1,0,0),1:T,4:I[0],5:I[1],6:I[2],7:(.76,1.1,.035,f>0),8:(0,0,1,0),9:(0,1.65,0,0)}
        o=run(words('TaN' if new else 'TaP'),{('TEXCOORD',0):uv},con,{0:(np.concatenate([c,c[...,:1]],-1),'point'),1:(z[...,None],'point'),2:(hist,'clamp')},(H,W)); hist=o.astype(np.float32)
    return c,o[...,:3]
R=[]
for new in (0,1):
    row=[]
    for F in (.12,.35,.6,.85):
        c,o=taa(F,new); m,_=leaf(X,Y); inn=m.copy()
        for s in ((3,0),(-3,0),(0,3),(0,-3)): inn&=np.roll(m,s,(0,1))
        d=o-(bg*(1-F)+leaf(X,Y)[1]*F); row.append(o); print('стало' if new else 'было ','%2d%%'%(F*100),'сетка: отклонение от ровной прозрачности %.4f'%np.sqrt((d[inn]**2).mean()),' вне листьев изменено %.5f'%abs(o-bg)[~(m|np.roll(m,3,0)|np.roll(m,-3,0)|np.roll(m,3,1)|np.roll(m,-3,1))].max())
    R.append(np.concatenate(row,1))
Image.fromarray((np.clip(np.concatenate(R,0),0,1)*255).astype(np.uint8)).save(sys.argv[1])

"""Атлас RMA_All_Flowers_01A (7bab356d, родной 256x128): плющ, свисающие ветки с цветами, кустики. Рисуется по листику по местам и цветам исходника. ivy.py [save] — превью S/ivy2.jpg"""
import sys,os,io,struct,shutil,numpy as np; sys.path.insert(0,'ai_textures')
from covers import hd
from PIL import Image,ImageDraw
import flora; from flora import *
K='7bab356d'; W,H=2048,1024; Q=2; S='/tmp/acb-graphics-lab/'; r=np.random.default_rng(11)
o=hd(0x7bab356d,'gfx/hd_was' if os.path.exists(f'gfx/hd_was/{K}.tex') else 'gfx/hd'); T=next(a for a in o if a.shape[1]==256).astype(np.float32); h,w=T.shape[:2]; al=T[...,3]; c=T[...,:3]; R_,G_,B_=[c[...,i] for i in range(3)]
im=Image.new('RGB',(W*Q,H*Q),(40,48,24)); M=Image.new('L',(W*Q,H*Q),0); D,E=ImageDraw.Draw(im),ImageDraw.Draw(M); flora.pen(D,E,r); k=W*Q/w; op=al>105
pink=op&(R_>G_*1.22)&(R_>55); yel=op&(R_>B_*2.1)&(R_>G_*.98)&(R_>85)&~pink; gr=op&~pink&~yel
def near(m,y,x):      # цвет зелени рядом
    y0,y1,x0,x1=max(y-3,0),y+4,max(x-3,0),x+4; q=m[y0:y1,x0:x1]; return c[y0:y1,x0:x1][q].mean(0) if q.any() else np.array([70,88,38.])
def pts(m,box,n):
    q=np.zeros_like(m); x0,y0,x1,y1=box; q[int(y0*h):int(np.ceil(y1*h)),int(x0*w):int(np.ceil(x1*w))]=True; ys,xs=np.nonzero(m&q); i=r.integers(0,len(xs),int(len(xs)*n)); return xs[i],ys[i]
def inside(x,y): return 0<=x<w and 0<=y<h and al[int(y),int(x)]>70
def sprig(box,n,L,ra,ang,spread,kind='oval'):   # n листьев на точку исходника
    xs,ys=pts(gr|((pink|yel)),box,n); z=np.sort(r.random(len(xs)))
    for x,y,q in zip(xs,ys,z):
        g=near(gr,y,x); g=g*(.50+.72*q)*r.normal(1,.10)*np.array([r.uniform(.9,1.14),1,r.uniform(.85,1.1)]); a=ang(x/w,y/h)+r.normal(0,spread); l=L*r.uniform(.7,1.2)*k; px,py=(x+r.random())*k,(y+r.random())*k
        if not inside((px+np.cos(a)*l*.75)/k,(py+np.sin(a)*l*.75)/k): a+=np.pi*r.uniform(.6,1.4)
        if not inside((px+np.cos(a)*l*.6)/k,(py+np.sin(a)*l*.6)/k): l*=.6
        if kind=='ivy': ivy(px,py,a,l,g,r.uniform(.8,1.1))
        else: leaf(px,py,a,l,l*ra*r.uniform(.85,1.15),g,veins=3 if l>26 else 0,tip=1.35,bend=r.normal(0,.16))
def blooms(m,box,R,cs,n,step):      # цветы по пятнам цвета, не чаще step точек
    xs,ys=pts(m,box,3); got=[]
    for x,y in zip(xs,ys):
        if all((x-u)**2+(y-v)**2>step*step for u,v in got): got.append((x,y))
    for x,y in got: q=np.asarray(cs[r.integers(len(cs))],float)*r.uniform(.85,1.12); flower((x+.5)*k,(y+.5)*k,R*k*r.uniform(.8,1.15),q,n=n,a0=r.uniform(0,1.3),wd=.80)
    return len(got)
def stems(box,x0,y0,n,ln,down=1):      # тонкие веточки от точки подвеса, чтобы листья не висели в воздухе
    for i in range(n): t=np.linspace(0,1,14); xs,ys=pts(op,box,.02); e=(xs[0],ys[0]); X_=(x0*w+(e[0]-x0*w)*t+np.sin(t*5+i)*1.1)*k; Y_=(y0*h+(e[1]-y0*h)*t)*k; D.line(list(zip(X_,Y_)),fill=(62,54,32),width=7); E.line(list(zip(X_,Y_)),fill=255,width=7)
P=np.pi/2
sprig((0,0,.452,1),.135,8.6,0,lambda x,y:-P,.55,'ivy')
stems((.452,.02,.79,.72),.565,.0,16,1); sprig((.452,0,.792,.775),.80,4.6,.42,lambda x,y:P+(.57-x)*3.2,.55); a=blooms(pink,(.452,0,.792,.775),3.1,[(178,58,108),(160,46,94),(196,92,134),(136,38,80)],5,4.7)
stems((.79,0,.89,.31),.845,.0,8,1); sprig((.79,0,.892,.325),1.1,3.6,.36,lambda x,y:P+(.845-x)*5,.6); b_=blooms(pink,(.79,0,.892,.325),2.4,[(196,82,108),(214,128,128)],5,3)
sprig((.79,.325,.892,.525),1.4,3.8,.55,lambda x,y:P,1.0)
sprig((.45,.79,.775,1),1.25,4.0,.34,lambda x,y:P+((.532 if x<.6 else .69)-x)*7,.5)
stems((.90,0,1,.5),.935,.0,7,1); sprig((.892,0,1,.325),1.15,4.4,.44,lambda x,y:P,.7); sprig((.80,.27,1,1),1.0,4.0,.50,lambda x,y:P+(.93-x)*4,.8); y_=blooms(yel,(.79,.5,1,1),1.8,[(226,186,52),(208,160,36),(238,206,92)],5,2.6)
O=np.dstack([np.asarray(im.resize((W,H),Image.BOX)),np.asarray(M.resize((W,H),Image.BOX))]); print('цветов',a,b_,y_,'непрозрачно было %.3f стало %.3f'%(op.mean(),(O[...,3]>128).mean())); f=O[...,3:]/255.
print('цвет было',c[op].mean(0).round(),'стало',O[...,:3][O[...,3]>128].mean(0).round())
g=c[op].mean(0)/np.maximum(O[...,:3][O[...,3]>128].mean(0),1); g=g.mean(); O[...,:3]=np.clip(O[...,:3]*np.clip(g,.8,1.35),0,255)
C=O[...,:3].astype(np.float32); fill=np.broadcast_to(c[op].mean(0),C.shape).astype(np.float32)
for s in (64,16,4):
    F=lambda q:np.dstack([np.asarray(Image.fromarray(q[...,i].astype(np.float32)).resize((W//s,H//s),Image.BOX).resize((W,H),Image.BILINEAR)) for i in range(q.shape[2])]); kk=F(f); fill=np.where(kk>.03,F(C*f)/np.maximum(kk,1e-3),fill)
O[...,:3]=np.where(f>.03,C,fill).clip(0,255); bg=np.array([60,60,90.]); Image.fromarray((O[...,:3]*(O[...,3:]/255.)+bg*(1-O[...,3:]/255.)).astype(np.uint8)).save(S+'ivy2.jpg',quality=93)
if 'save' in sys.argv:
    os.makedirs('gfx/hd_was',exist_ok=True)
    if not os.path.exists(f'gfx/hd_was/{K}.tex'): shutil.copy2(f'gfx/hd/{K}.tex',f'gfx/hd_was/{K}.tex')
    d=[]; q=O.astype(np.float32); a0=(O[...,3]>128).mean()
    while True:
        u=q.copy()
        if len(d) and min(q.shape[:2])>=4: z=u[...,3]; u[...,3]=np.clip(z*next((t for t in np.linspace(1,2.4,29) if (z*t>128).mean()>=a0*.98),2.4),0,255)
        t=io.BytesIO(); Image.fromarray(u.round().clip(0,255).astype(np.uint8)).save(t,'DDS',pixel_format='DXT5'); d.append(t.getvalue()[128:])
        if q.shape[0]==1 and q.shape[1]==1: break
        a_=2 if q.shape[0]>1 else 1; b=2 if q.shape[1]>1 else 1; q=q.reshape(q.shape[0]//a_,a_,q.shape[1]//b,b,4).mean((1,3))
    b=struct.pack('<4s2I4sI',b'HD01',W,H,b'DXT5',len(d))+b''.join(d); p=f'gfx/hd/{K}.tex'; open(p+'.tmp','wb').write(b); os.replace(p+'.tmp',p); print('записано',len(b),'уровней',len(d))

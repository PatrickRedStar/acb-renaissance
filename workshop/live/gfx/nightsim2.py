"""nightsim2.py: примерка выразительной ночи на кадрах сборки 14f (без притемнения). Варианты: доля лунного света, холод, глубина теней, прибавка огню."""
import sys; from PIL import Image, ImageDraw; import numpy as np
LW=np.array([.2126,.7152,.0722]); lin=lambda a:np.where(a<=.04045,a/12.92,((a+.055)/1.055)**2.4); srgb=lambda a:np.where(a<=.0031308,a*12.92,1.055*np.maximum(a,1e-9)**(1/2.4)-.055)
ss=lambda a,b,x:(lambda t:t*t*(3-2*t))(np.clip((x-a)/(b-a),0,1))
def night(img,D,cool=0,deep=0,fire=0):
    x=lin(img); y=x@LW; v=np.sqrt(y); w=np.minimum(x[...,0]-x[...,1],1.4*(x[...,1]-x[...,2]))/np.maximum(y,1e-4); f=ss(.12,.45,w)*ss(.01,.06,y); m=1-f
    k=(1-D*m)*(1-deep*m*(1-ss(.0,.45,v)))*(1+fire*f*(1-y)); t=np.stack([1-.55*cool*m,np.ones_like(m),1+cool*m],-1); r=x*t; r*=(y*k/np.maximum(r@LW,1e-9))[...,None]
    hi=r.max(-1); yy=r@LW; s=np.minimum(1,(1-yy)/np.maximum(hi-yy,1e-6)); r=yy[...,None]+(r-yy[...,None])*s[...,None]; return srgb(np.clip(r,0,1))
V={'сейчас (14h)':(.32,),'A':(.42,.10,.15,.12),'B':(.48,.18,.25,.22),'C':(.55,.28,.35,.35)}
if __name__=='__main__':
    F=sys.argv[1:] or ['f14n_r2','f14n_r0','night0/roam_33','night0/roam_36']; o=Image.new('RGB',(483*4,273*len(F))); d=ImageDraw.Draw(o); big=Image.new('RGB',(1930,1090))
    for i,n in enumerate(F):
        a=np.asarray(Image.open(f'shots/{n}.png').convert('RGB').resize((960,540),Image.LANCZOS))/255.
        for j,(k,p) in enumerate(V.items()):
            q=Image.fromarray((night(a,*p)*255+.5).clip(0,255).astype('u1')); o.paste(q.resize((480,270),Image.LANCZOS),(j*483,i*273)); d.text((j*483+230,i*273+3),k,fill=(255,255,0))
            if i==0: big.paste(q,(j%2*965,j//2*545))
    o.save('shots/night2.jpg',quality=90); big.save('shots/night2big.jpg',quality=90)

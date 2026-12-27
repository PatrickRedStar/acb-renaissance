"""Рисование листьев и цветов по одному: общая часть bushside.py и ivy.py. Перед работой pen(цвет, прозрачность, случай)."""
import numpy as np
D=E=r=None
def pen(d,e,g):
    global D,E,r; D,E,r=d,e,g
c3=lambda c,s=1.: tuple(np.clip(np.asarray(c,float)*s,0,255).astype(int).tolist())
def leaf(cx,cy,a,L,W,c,veins=5,wave=.0,tip=1.5,bend=0.):   # лист: две половины, жилки, край светлее
    u=np.linspace(0,1,25); pr=np.sin(np.pi*u**(1/tip))**.9*(1-.15*u); t=u*L; o=bend*L*(u*u); ca,sa=np.cos(a),np.sin(a); mx,my=cx+t*ca-o*sa,cy+t*sa+o*ca; w=W*.5*pr*(1+wave*np.sin(u*40)*(u>.1)); l=list(zip(mx-sa*w,my+ca*w)); q=list(zip(mx+sa*w,my-ca*w)); m=list(zip(mx,my)); s=L*.014
    D.polygon([(x+s,y+s) for x,y in l+q[::-1]],fill=c3(c,.45)); D.polygon(l+m[::-1],fill=c3(c,1.1)); D.polygon(q+m[::-1],fill=c3(c,.86)); E.polygon(l+q[::-1],fill=255)
    for i in range(veins):
        j=int(3+i*18/max(veins,1)); k=min(j+4,24); D.line([m[j],l[k]],fill=c3(c,.93),width=max(2,int(L*.012))); D.line([m[j],q[k]],fill=c3(c,1.02),width=max(2,int(L*.012)))
    D.line(m,fill=c3(c,1.32),width=max(2,int(L*.022))); D.line(l,fill=c3(c,1.2),width=max(1,int(L*.010)))
def petal(cx,cy,a,L,W,c,cup=.0):   # лепесток: светлый к краю, складка и тонкие полоски от середины
    u=np.linspace(0,1,21); pr=np.sin(np.pi*np.clip(u,0,1)**1.35)**.75; pr[0]=.10; ca,sa=np.cos(a),np.sin(a)
    for f,s in ((1.06,.62),(1.,.98),(.78,1.06),(.5,1.12)):
        w=W*.5*pr*f; x,y=cx+u*L*ca,cy+u*L*sa; D.polygon(list(zip(x-sa*w,y+ca*w))+list(zip(x+sa*w,y-ca*w))[::-1],fill=c3(c,s))
        if f==1.06: E.polygon(list(zip(x-sa*w,y+ca*w))+list(zip(x+sa*w,y-ca*w))[::-1],fill=255)
    for k in (-.5,-.25,0,.25,.5): w=W*.5*pr*k; e=slice(1,17); D.line(list(zip((cx+u*L*ca-sa*w)[e],(cy+u*L*sa+ca*w)[e])),fill=c3(c,.93 if k else .87),width=max(2,int(L*.012)))
def flower(cx,cy,R,c,n=5,a0=0.,wd=.62,mid=(225,190,90)):
    for i in range(n): petal(cx,cy,a0+i*2*np.pi/n+r.normal(0,.06),R*r.uniform(.92,1.05),R*wd,np.asarray(c)*r.uniform(.93,1.06))
    m=np.asarray(mid,float); D.ellipse([cx-R*.13,cy-R*.13,cx+R*.13,cy+R*.13],fill=c3(m,.55))
    for i in range(14): a=r.uniform(0,6.28); d=R*.14*r.random()**.5; s=R*.028; D.ellipse([cx+d*np.cos(a)-s,cy+d*np.sin(a)-s,cx+d*np.cos(a)+s,cy+d*np.sin(a)+s],fill=c3(m,r.uniform(.8,1.15)))
def ivy(cx,cy,a,L,c,lob=1.):   # лист плюща: пять лопастей, светлые жилки от черешка
    P=np.array([(0,.02),(-.10,.30),(.10,.52),(.34,.40),(.50,.20),(1.,0)]); P[1:5,1]*=lob; up=[]      # вдоль, поперёк — половина листа
    for (x0,y0),(x1,y1) in zip(P[:-1],P[1:]):
        for t in np.linspace(0,1,5)[:-1]: k=1+.10*np.sin(np.pi*t); up.append(((x0+(x1-x0)*t),(y0+(y1-y0)*t)*k))
    up.append((1.,0.)); up=np.array(up); ca,sa=np.cos(a),np.sin(a); f=lambda q,s: [(cx+(x*ca-s*y*sa)*L,cy+(x*sa+s*y*ca)*L) for x,y in q]; l,q=f(up,1),f(up,-1); s=L*.035
    D.polygon([(x+s,y+s) for x,y in l+q[::-1]],fill=c3(c,.42)); D.polygon(l,fill=c3(c,1.10)); D.polygon(q,fill=c3(c,.88)); E.polygon(l+q[::-1],fill=255); o=f([(.02,0)],1)[0]
    for x,y in ((.92,0),(.09,.44*lob),(.09,-.44*lob),(.42,.22*lob),(.42,-.22*lob)): D.line([o,f([(x,y)],1)[0]],fill=c3(c,1.45),width=max(2,int(L*.022)))

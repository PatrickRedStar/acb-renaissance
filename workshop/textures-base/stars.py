"""stars.py ВЫХОД.png [час] [ширина] — ночное небо со звёздами на процессоре, теми же формулами, что gfx/ao/skyup.hlsl. Слева без звёзд, справа со звёздами. Кадр — кусок экрана 2560 точек один к одному."""
import sys; sys.path[:0]=['ai_textures']; import numpy as np, sky; from PIL import Image
S=48.      # CELLS
fr=lambda x:x-np.floor(x)
def h3(p):
    q=fr(p[...,[0,1,0]]*np.array([.1031,.1030,.0973],np.float32)); q=q+(q*(q[...,[1,2,0]]+33.33)).sum(-1,keepdims=True); return fr((q[...,[0,0,1]]+q[...,[1,2,2]])*q[...,[2,1,0]])
def stars(v,px):
    v=np.asarray(v,np.float32)
    o=v[...,:2]/(np.abs(v[...,:1])+np.abs(v[...,1:2])+np.maximum(v[...,2:],1e-3)); u=np.stack([o[...,0]+o[...,1],o[...,0]-o[...,1]],-1)*S; c=np.floor(u); h=h3(c+200); p=(c+.2+.6*h[...,:2])/S
    q=np.stack([p[...,0]+p[...,1],p[...,0]-p[...,1]],-1)*.5; s=np.concatenate([q,1-np.abs(q).sum(-1,keepdims=True)],-1); s/=np.linalg.norm(s,axis=-1,keepdims=True); d=v-s
    b=np.where(h[...,2]<.4,np.minimum(.24*np.maximum(h[...,2]/.4,1e-4)**-.4,1),0); r=px*(.9+.6*b); e=fr(h[...,2]*977)
    t=np.stack([.85+.15*e,.92+.04*e,1.08-.3*e],-1); return (b*np.exp(-(d*d).sum(-1)/np.maximum(r*r,1e-12)))[...,None]*t, b
if __name__=='__main__':
    W=int(sys.argv[3]) if len(sys.argv)>3 else 1280; H,fov,pitch,hr=W*9//16,2*np.degrees(np.arctan(W/2560*np.tan(np.radians(34)))),24,float(sys.argv[2]) if len(sys.argv)>2 else 23.; s_=np.array([-45,78,42.]); s_/=np.linalg.norm(s_); el,az=np.degrees(np.arcsin(s_[2])),np.degrees(np.arctan2(s_[0],s_[1])); yaw=az+150
    img,al=sky.sky(W,H,fov,pitch,yaw,el,az,hour=hr); p,y=np.radians([pitch,yaw]); f=np.array([np.cos(p)*np.sin(y),np.cos(p)*np.cos(y),np.sin(p)]); r=np.array([np.cos(y),-np.sin(y),0]); u=np.cross(r,f); T=np.tan(np.radians(fov)/2)
    X,Y=np.meshgrid((np.arange(W)+.5)/W*2-1,1-(np.arange(H)+.5)/H*2); v=f+X[...,None]*T*r+Y[...,None]*T*H/W*u; v/=np.linalg.norm(v,axis=-1,keepdims=True); L=np.array([.3,.59,.11])
    (zen,hor,*_),w,l=sky.light(hr); t=(1-np.maximum(v[...,2],0))**4; base=zen+(hor-zen)*t[...,None]; c=(img-base)@L; print('ясное небо',(base@L).mean().round(3),'разница: чистое',np.percentile(c[al<.02],[1,50,99]).round(4) if (al<.02).any() else '-','облако',np.percentile(c[al>.9],[1,10,50,90]).round(4) if (al>.9).any() else '-')
    night=sky.ss(20.7,21.9,hr) if hr>12 else 1-sky.ss(4.4,5.6,hr)
    vis=(1-np.maximum(al,sky.ss(.006,.03,c)))*(1-sky.ss(.999,.9998,v@s_))
    st,b=stars(v,2*T/W); ext=sky.ss(.12,.30,v[...,2]); o=img+st*(vis*ext*night)[...,None]
    j=fr(52.9829189*fr(np.arange(W,dtype=np.float32)*.00583715+np.arange(H,dtype=np.float32)[:,None]*.06711056))[...,None]-.5; Image.fromarray((np.clip(np.hstack([img,o+j/255]),0,1)*255+.5).astype(np.uint8)).save(sys.argv[1])

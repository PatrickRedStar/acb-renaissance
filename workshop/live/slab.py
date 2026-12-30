import sys,numpy as np; sys.path.insert(0,'../../next/shade'); from test_shade import *
def slab(dist=5.,yaw=.5,pitch=.0,out=.08,w=.55,h=.4,W=480,H=270,ty=.09):
    """каменная плита out м от стены, глаз сбоку; возвращает глубину и какой гранью виден пиксель: 0 стена 1 лицо 2 бок 3 верх"""
    x,y=np.meshgrid(((np.arange(W)+.5)/W*2-1)*ty*W/H,(1-(np.arange(H)+.5)/H*2)*ty); c,s=np.cos(yaw),np.sin(yaw); cp,sp=np.cos(pitch),np.sin(pitch)
    r=np.stack([x,y*cp+sp,cp-y*sp],-1); ray=np.stack([r[...,0]*c-r[...,2]*s,r[...,1],r[...,0]*s+r[...,2]*c],-1)      # мир: стена z=0, глаз при z<0
    eye=-np.array([-s*cp,sp,c*cp])*dist; lo,hi=np.array([-w/2,-h/2,-out]),np.array([w/2,h/2,0]); a,b=(lo-eye)/ray,(hi-eye)/ray; n,f=np.minimum(a,b),np.maximum(a,b); near=n.max(-1); hit=near<f.min(-1); wall=-eye[2]/ray[...,2]; t=np.where(hit&(near<wall),near,wall); side=np.where(hit&(near<wall),np.array([2,3,1])[n.argmax(-1)],0)
    return t,side,(ty*W/H,ty)
if __name__=='__main__':
    for dist in (2.5,5,10):
        for out in (.04,.08,.2,.5):
            z,side,t=slab(dist,.5,-.35,out); r=[]
            for name,code in (('новая',P['ShPs']),('старая',OLD)):
                a=corner(code,z,T=t,scale=1440 if 0 else 270*1.0); r.append(' '.join('%.2f'%(a[side==k].mean() if (side==k).any() else -1) for k in range(4)))
            print('до плиты %.1f м, выступ %.2f: стена/лицо/бок/верх затемнение'%(dist,out),r)

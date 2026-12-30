"""flick.py CLIP OUT.jpg: blinking after removing stale captures and following each 32 px block.
A block blinks when picture B differs from both A and C while A and C, moved onto B, agree."""
import sys,numpy as np; from PIL import Image; from aba import load
f=load(sys.argv[1]); g=f.astype(np.float32).mean(3); n=len(g)
keep=[0]
for i in range(1,n):
    if any(abs(g[i,::3,::3]-g[k,::3,::3]).mean()<.6 for k in keep[-4:]): continue
    keep.append(i)
K=np.array(keep); B=32; M=16; H,W=g.shape[1:]; ys=np.arange(M,H-B-M+1,B); xs=np.arange(M,W-B-M+1,B)
win=lambda a,m: np.stack([a[y-m:y+B+m,x-m:x+B+m] for y in ys for x in xs])
def follow(b,a):
    """a moved onto b for every block"""
    s=B+2*M; bb=win(b,M); aa=win(a,M); w=np.hanning(s)[:,None]*np.hanning(s)
    F=np.fft.rfft2((bb-bb.mean((1,2),keepdims=True))*w)*np.conj(np.fft.rfft2((aa-aa.mean((1,2),keepdims=True))*w)); c=np.fft.irfft2(F/(abs(F)+20),(s,s))
    p=c.reshape(len(c),-1).argmax(1); dy=(p//s+s//2)%s-s//2; dx=(p%s+s//2)%s-s//2; ok=(abs(dy)<=M)&(abs(dx)<=M)
    return np.stack([q[M-(0 if not o else y):][:B,M-(0 if not o else x):][:,:B] if o and M-y>=0 and M-x>=0 else q[M:M+B,M:M+B] for q,y,x,o in zip(aa,dy,dx,ok)]),ok
hud=np.array([len(sys.argv)<4 and y<235 and x<240 for y in ys for x in xs])      # overlay, health, texts
sm=lambda z:z.reshape(-1,8,4,8,4).mean((2,4))
# slow change: the same block 24 pictures later, camera nearly still, no change of light over the whole view
G=24; ev=[]
hud=np.array([y<235 and x<240 for y in ys for x in xs]) if len(sys.argv)<4 else np.zeros(len(ys)*len(xs),bool)
for j in range(0,len(K)-G,6):
    p=[follow(g[K[j+G]],g[K[j+q]]) for q in (0,12)]; b=win(g[K[j+G]],0); a,m=p[0][0],p[1][0]; ok=p[0][1]&p[1][1]&~hud
    z=lambda v:(lambda q:q-q.mean((1,2),keepdims=True))(sm(v)); a,m,b=z(a),z(m),z(b)
    n=lambda u,v:(u*v).sum((1,2))/np.sqrt((u*u).sum((1,2))*(v*v).sum((1,2))+1)
    ab_,am,mb=n(a,b),n(a,m),n(m,b); hit=ok&(b.std((1,2))>5)&(a.std((1,2))>3)&(ab_<.75)&(am>ab_+.05)&(mb>ab_+.05)&(np.minimum(am,mb)>.8)
    if hit.any(): ev.append((int(hit.sum()),j,np.where(hit)[0],float(ab_[hit].min())))
print('windows with slow change',len(ev)); ev.sort(key=lambda e:-e[0]); o=np.zeros((4*360,1920,3),np.uint8); used=[]
for s_,j,h,m in ev:
    if any(abs(j-u)<60 for u in used) or len(used)>3: continue
    r=len(used); used.append(j); print('t=%d..%d'%(K[j],K[j+G]),'blocks',s_,'corr',round(m,2))
    for q,u in enumerate((0,12,24)): o[r*360:r*360+360,q*640:q*640+640]=f[K[j+u]]
    for k in h:
        y,x=ys[k//len(xs)]+r*360,xs[k%len(xs)]+1280; o[y:y+32,[x,x+31]]=(255,0,255); o[[y,y+31],x:x+32]=(255,0,255)
Image.fromarray(o).save(sys.argv[2],quality=88)

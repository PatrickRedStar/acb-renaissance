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
tot=np.zeros(len(ys)*len(xs)); ev=[]
sm=lambda z:z.reshape(-1,8,4,8,4).mean((2,4))
for j in range(1,len(K)-1):
    a,o1=follow(g[K[j]],g[K[j-1]]); c,o2=follow(g[K[j]],g[K[j+1]]); b=win(g[K[j]],0); a,b,c=sm(a),sm(b),sm(c)
    ac=abs(a-c).mean((1,2)); d=np.minimum(abs(b-a).mean((1,2)),abs(b-c).mean((1,2)))
    hit=o1&o2&(d>1.5)&(d>2.5*ac+.7)&~hud; tot+=hit
    if 3<hit.sum()<120: ev.append((float(d[hit].sum()),j,np.where(hit)[0],float(d[hit].max())))
print('blinking blocks per picture',sorted((len(e[2]) for e in ev),reverse=True)[:20]); print('captured',n,'distinct',len(K),'pictures with blinks',len(ev)); print(tot.reshape(len(ys),len(xs)).astype(int))
ev.sort(key=lambda e:-e[0]); o=np.zeros((8*360,1920,3),np.uint8)
for r,(s,j,h,m) in enumerate(ev[:8]):
    print('t=%d'%K[j],'sum%.0f max%.0f'%(s,m),'blocks',len(h))
    for q in range(3): o[r*360:r*360+360,q*640:q*640+640]=f[K[j-1+q]]
    for k in h:
        y,x=ys[k//len(xs)]+r*360,xs[k%len(xs)]+640; o[y:y+32,[x,x+31]]=(255,0,255); o[[y,y+31],x:x+32]=(255,0,255)
Image.fromarray(o).save(sys.argv[2],quality=88)

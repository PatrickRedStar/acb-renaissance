import sys;from block import *
o=open(S+'here.bin','wb')
for c in ([-2.5,-143.2],[-7.5,-147.5]):
    c=np.array([*c,0.],float)
    # camera height from the street under it
    P,F,G,names=scene(c,30);up=np.cross(P[:,1]-P[:,0],P[:,2]-P[:,0]);g=(F&1>0)&(abs(up[:,2])>.9*np.linalg.norm(up,axis=1))
    d=np.abs(P[:,:,:2].mean(1)-c[:2]).max(1);near=g&(d<4);print('ground near',near.sum(),'z',np.percentile(P[near][:,:,2],[0,50,100]) if near.any() else None)
    c[2]=5.95
    print(c,'faces',len(P),'ground',int(g.sum()));[print('   ',n,v) for v,n in names.most_common(14)]
    o.write(np.array([len(P)],'<i4').tobytes()+c.astype('<f4').tobytes()+P.tobytes()+F.astype('<i4').tobytes()+G.astype('<i4').tobytes())
import json;NM=json.load(open(T+'night/names.json'));open(S+'keys.txt','w').write('\n'.join(k+' '+str(NM.get(k,['?'])[0]) for k in KI))

# My real meshes against holds.covered / false_hold on the 75 houses.
import sys,re,os,numpy as np
from collections import Counter,defaultdict
sys.dont_write_bytecode=True;os.nice(5)
T=__import__('os').path.abspath(__file__+'/../../../..')+'/workshop/'
sys.path[:0]=[T+'holds'];import holds as H
S=__import__('os').path.abspath(__file__+'/../../../..')+'/workshop/attic/props/'
VT=np.dtype([('p','<f4',3),('n','u1',4),('t','u1',4),('c','u1',4),('uv','<i2',2),('ao','u1',4)])
def meshes(f,n=None):
    b=open(f,'rb').read();o=0;R=[]
    while o<len(b) and (n is None or len(R)<n):
        nv,nt,sol=np.frombuffer(b,'<i4',3,o);o+=12;V=np.frombuffer(b,VT,nv,o);o+=32*nv;I=np.frombuffer(b,'<u2',3*nt,o).reshape(-1,3);o+=6*nt;R.append((V['p'].astype('f4')/262136)[I])
    return R
G=meshes(S+'meshes.bin');names={8:'lantern',9:'line',10:'cloth',11:'ivy'};n=Counter();bad=defaultdict(list);false=defaultdict(list);cache={}
for off in sys.argv[1:] or ['0','13.8']:
    own=meshes(S+f'h{off}.bin');fo=float(off)
    for l in open(S+f'h{off}.txt'):
        w=l.split();k=int(w[2]);x=[float(q) for q in w[3:11]];i=int(re.search(r'\.(\d+)\.npz$',w[1])[1])
        if i not in cache:
            m=H.mesh(i);cache[i]=(m[1],H.holds(i))
        tri,hs=cache[i]
        if not hs: continue
        P=own[int(w[11])] if k>=10 else G[2*k]
        q=P@np.array([[x[3],-x[4],0],[x[4],x[3],0],[0,0,1]],'f4').T+np.array([x[0]-fo,x[1]-.7*fo,x[2]],'f4')
        nm=names.get(k,'street');n[nm]+=1;lo,hi=q.reshape(-1,3).min(0)-.5,q.reshape(-1,3).max(0)+.5;worst=(0,0,0,'','','','')
        for h in hs:
            a,b=np.minimum(h['a'],h['b']),np.maximum(h['a'],h['b'])
            if (b<lo).any() or (a>hi).any(): continue
            hard=H.covered(h,q,tri);soft=H.covered(h,q,tri,soft=True) if k>=10 and hard>.1 else hard
            worst=max(worst,(round(soft,2),round(hard,2),round(float(h['out']),3),'dz %.2f'%((h['a'][2]+h['b'][2])/2-x[2]),'len %.2f'%np.linalg.norm(h['b']-h['a']),h['kind'],'front %.2f'%h['front']))
        if worst[1]>.1: bad[nm].append((*worst,off,w[1][:44],w[11]))
        if k<10:
            ids=np.unique(np.round(q.reshape(-1,3),4),axis=0,return_inverse=True)[1].reshape(-1,3);lab=np.arange(ids.max()+1)
            while 1:
                m=lab[ids].min(1);new=lab.copy()
                for c in range(3): np.minimum.at(new,ids[:,c],m)
                if (new==lab).all(): break
                lab=new
            f=None
            if k not in (2,9): lab[:]=0
            for u in np.unique(lab): f=f or H.false_hold(q[lab[ids[:,0]]==u],hs,tri,x[7]+.4)
            if f: false[nm].append((k,)+tuple(round(float(v),2) for v in f))
print(dict(n))
for k,v in bad.items(): print(k,'covers >10%:',len(v),'after soft rule:',sum(b[0]>.1 for b in v));print(*sorted(v,reverse=True)[:9],sep='\n')
for k,v in false.items(): print('false hold',k,len(v),Counter(b[0] for b in v),v[:3])

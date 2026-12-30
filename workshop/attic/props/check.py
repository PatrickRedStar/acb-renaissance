# Independent check: props against the game's own hold edges (GuidanceSystem), not my geometry rule.
import pickle,glob,re,sys,numpy as np
from collections import Counter
S=__import__('os').path.abspath(__file__+'/../../../..')+'/workshop/attic/props/'
by={}
for name,M,ids,s in pickle.load(open('holds/DataPC_ACR_Rome.holds.pkl','rb')):
    for i in ids: by.setdefault(i,s)
H={'lantern':(.17,.43,.10,.80),'line':(1.02,.24,.06,1.12)}
near={k:[] for k in ('lantern','line','barrel etc')};cov=Counter();best=[];total=Counter()
for off in ('0','4.6','9.2','13.8','18.4','20.7'):
    for l in open(S+f'h{off}.txt'):
        w=l.split();nm=w[1].replace('@',' ');k=int(w[2]);x=np.array([float(q) for q in w[3:11]]);i=int(re.search(r'\.(\d+)\.npz$',nm)[1])
        if i not in by: total['house without holds']+=1;continue
        s=by[i];o=float(off);a=s['v'][s['e'][:,0]]+[o,o*.7,0];b=s['v'][s['e'][:,1]]+[o,o*.7,0]
        t=np.linspace(0,1,15)[:,None,None];q=(a*(1-t)+b*t).reshape(-1,3)
        # local axes
        if k>=8: tx=np.array([x[3],x[4],0]);n=np.array([x[4],-x[3],0])
        else: n=np.array([x[0]-x[5],x[1]-x[6],0]);n/=np.linalg.norm(n);tx=np.array([-n[1],n[0],0])
        d=q-x[:3];sx=d@tx;out=(q-np.array([x[5],x[6],0]))@n;z=d[:,2]
        if k in(8,9):
            e=H['lantern' if k==8 else 'line'];gap=np.maximum(np.maximum(np.abs(sx)-e[0],np.maximum(z-e[2],-e[3]-z)),0);m=(out>-.35)&(out<1.2);near['lantern' if k==8 else 'line'].append(np.hypot(np.maximum(np.abs(sx)-e[0],0),np.maximum(np.maximum(z-e[2],-e[3]-z),0))[m].min() if m.any() else 9)
            G=near['lantern' if k==8 else 'line'][-1]
            if G<.28 and '-v' in sys.argv:
                g2=np.hypot(np.maximum(np.abs(sx)-e[0],0),np.maximum(np.maximum(z-e[2],-e[3]-z),0));j=np.where(m&(g2<.28))[0];print(k,off,nm[:44],'gap %.2f'%G,'along',sx[j].min().round(2),sx[j].max().round(2),'out',out[j].min().round(3),out[j].max().round(3),'z',z[j].min().round(2),z[j].max().round(2))
        elif k<8:
            m=(out>-.35)&(out<1.2)&(np.abs(sx)<.65)&(z>.3)&(z<3);near['barrel etc'].append(0 if m.any() else 1)
            if m.any() and '-v' in sys.argv: print('gap under a hold',k,off,nm[:44],'along',sx[m].min().round(2),sx[m].max().round(2),'out',out[m].min().round(2),out[m].max().round(2),'z',z[m].min().round(2),z[m].max().round(2))
        else:
            W,h0,h1=(.46,-.9,.05) if k==10 else (.6,0,2.8);m=(out>-.1)&(out<.45)&(np.abs(sx)<W)&(z>h0)&(z<h1);c=m.sum();cov[('cloth' if k==10 else 'ivy')+(' over a hold' if c else ' clear')]+=1
            if c: best.append((k,off,l.split()[1],w[11],round(float(np.median(z[m])),2),round(float(x[2]-x[7]+np.median(z[m])),2),int(c)))
for k,v in near.items():
    v=np.array(v)
    if len(v): print(k,len(v),'closest hold %.2f m, under 0.28 m: %d'%(v.min(),(v<.28).sum()) if k!='barrel etc' else 'with a hold right above: %d'%(v==0).sum())
print(cov,total);best.sort(key=lambda b:(-b[0]==10,-b[6]));print(*[b for b in best if b[0]==10][:8],sep='\n');print(*[b for b in best if b[0]==11][:14],sep='\n')

"""view.py LIST NEW_MAPS OUT.png [mesh id]: one real house on the CPU: installed maps, new maps, new maps with the holds layer.
Sun, sky light and tone are invented. Also prints the contrast of the edge line with the front 10 cm lower."""
import os, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image
import holds as H, extract
os.nice(19); LIST,NEW,OUT=map(Path,sys.argv[1:4]); I=int(sys.argv[4]) if len(sys.argv)>4 else 3593734977
sys.path.insert(0,str(H.T.parent/'next/holds')); import make
b=LIST.read_bytes(); _,_,n,pts=struct.unpack_from('<4s3I',b); E={struct.unpack_from('<2I',b,16+48*i):struct.unpack_from('<2I',b,28+48*i) for i in range(n)}
P_=np.frombuffer(b,np.dtype([('p','<i2',4),('uv','<i2',2)]),pts,16+48*n)
name,tri,ks=H.mesh(I); raw=H._mesh[0][extract.MESH][I][1]; m=extract.mesh(raw); w=make.words(raw); S=[]
for q in m['sub']:
    f=m['faces'][q[2]:q[2]+q[3]]; e=E.get((make.key(w,f),len(f)))
    if e: v=P_[e[0]:e[0]+4*e[1]]; S.append((v['p'][:,:3]*(v['p'][:,3:]*make.STEP),v['uv']/32767*16))
print(name,'submeshes with strips',len(S),'of',len(m['sub']))
from tone import tex, Skin
second=Skin(I).second
TX={}
def T(k,new):
    if (k,new) not in TX:
        p=NEW/(k+'.tex') if new and (NEW/(k+'.tex')).exists() else extract.GAME/'gfx_hd'/(k+'.tex')
        try: TX[k,new]=tex(p,1024)
        except (OSError,struct.error): TX[k,new]=np.full((1,1,3),.25,'f4')
    return TX[k,new]
N=(m['normal'][:,:3].astype('f4')-127)/127
class View:
    def __init__(s,cam,at,W,Hh,F):
        s.W,s.H,s.F=W,Hh,F; s.cam=np.array(cam,float); f=np.array(at,float)-s.cam; s.f=f/np.linalg.norm(f); r=np.cross(s.f,(0,0,1)); s.r=r/np.linalg.norm(r); s.u=np.cross(s.r,s.f); s.z=np.full((Hh,W),1e9)
    def tris(s,P,I,near=1.,write=True):
        q=P-s.cam; z=q@s.f; X=s.W/2+s.F*(q@s.r)/np.maximum(z,1e-6); Y=s.H/2-s.F*(q@s.u)/np.maximum(z,1e-6)
        for t,(a,b,c) in enumerate(I):
            if min(z[a],z[b],z[c])<.2: continue
            x0,x1=int(max(0,min(X[a],X[b],X[c]))),int(min(s.W-1,max(X[a],X[b],X[c])))+1; y0,y1=int(max(0,min(Y[a],Y[b],Y[c]))),int(min(s.H-1,max(Y[a],Y[b],Y[c])))+1
            d=(X[b]-X[a])*(Y[c]-Y[a])-(X[c]-X[a])*(Y[b]-Y[a])
            if x1<=x0 or y1<=y0 or abs(d)<1e-9: continue
            gx,gy=np.meshgrid(np.arange(x0,x1)+.5,np.arange(y0,y1)+.5); w1=((gx-X[a])*(Y[c]-Y[a])-(X[c]-X[a])*(gy-Y[a]))/d; w2=((X[b]-X[a])*(gy-Y[a])-(gx-X[a])*(Y[b]-Y[a]))/d; k=(w1>=0)&(w2>=0)&(w1+w2<=1)
            if not k.any(): continue
            w=np.stack([(1-w1-w2)/z[a],w1/z[b],w2/z[c]],-1)[k]; Z=1/w.sum(1); yy,xx=gy[k].astype(int),gx[k].astype(int); g=Z*near<s.z[yy,xx]
            if not g.any(): continue
            yield t,(w*Z[:,None])[g],yy[g],xx[g],Z[g]
            if write: s.z[yy[g],xx[g]]=Z[g]
    def house(s,sun):
        """Per pixel: colour key, uv and light, so that several map sets share one pass."""
        s.key=np.zeros((s.H,s.W),int); s.uv=np.zeros((s.H,s.W,2)); s.lit=np.zeros((s.H,s.W,3)); s.names=['']+sorted(set(zip(ks.tolist(),second.tolist()))); s.mix=np.zeros((s.H,s.W)); L=np.array(sun)/np.linalg.norm(sun); sh={}
        for t,w,yy,xx,Z in s.tris(m['p'],m['faces']):
            f=m['faces'][t]; n=w@N[f]; n/=np.linalg.norm(n,axis=1)[:,None]+1e-9; s.key[yy,xx]=s.names.index((str(ks[t]),str(second[t])),1); s.uv[yy,xx]=w@m['uv'][f]; s.mix[yy,xx]=w@(m['normal'][f][:,3]/255.); s.lit[yy,xx]=np.maximum(n@L,0)[:,None]*(1.5,1.3,1.)+(.40+.15*n[:,2:])*np.array((.8,.9,1.1))
        y,x=np.nonzero(s.key); P=s.cam+s.z[y,x,None]*(s.f+((x+.5-s.W/2)/s.F)[:,None]*s.r-((y+.5-s.H/2)/s.F)[:,None]*s.u)
        k=np.arange(0,len(P)); o=P-(P-s.cam)*.002; hit=np.zeros(len(P),bool); R=View(np.array(m['p']).mean(0)+L*60,m['p'].mean(0),1400,1400,5200)
        for _ in R.tris(m['p'],m['faces']): pass
        q=P-R.cam; z=q@R.f; u=(R.W/2+R.F*(q@R.r)/z).astype(int).clip(0,1399); v=(R.H/2-R.F*(q@R.u)/z).astype(int).clip(0,1399); dark=R.z[v,u]<z-.05
        amb=.42*np.array((.8,.9,1.1)); s.lit[y[dark],x[dark]]=np.minimum(s.lit[y[dark],x[dark]],amb)
    def colour(s,new):
        im=np.full((s.H,s.W,3),(.36,.46,.60))
        for i,k in enumerate(s.names):
            g=s.key==i
            if i and g.any():
                a=s.uv[g]; q=[t[(a[:,1]%1*t.shape[0]).astype(int)%t.shape[0],(a[:,0]%1*t.shape[1]).astype(int)%t.shape[1]] for t in (T(x,new) for x in k if x)]; x=s.mix[g][:,None] if len(q)>1 else 0; im[g]=(q[0]*(1-x)+q[-1]*x)*s.lit[g]*1.6
        return im
    def strips(s,im,weight):
        im=im.copy()
        for p,uv in S:
            I_=(np.arange(len(p)//4)[:,None,None]*4+np.array([[0,1,2],[0,2,3]])).reshape(-1,3)
            for t,w,yy,xx,Z in s.tris(p,I_,.992,False):
                u,v=(w@uv[I_[t]]).T; wear=.72+.28*np.sin(u*11+2.1*np.sin(u*4.7))*np.sin(u*29+v*6); g=np.where(v<1.5,np.clip(np.where(v<.4,v*2.5,(1-v)*1.6667),0,1)*wear*.34,-np.clip(3-v,0,1)*.24)
                im[yy,xx]*=np.clip((1+g*weight),0,2)[:,None]
        return im
down=lambda a,k:a.reshape(a.shape[0]//k,k,a.shape[1]//k,k,3).mean((1,3))
show=lambda a:(np.clip(a,0,1)**(1/2.2)*255+.5).astype('u1')
_all=[h for h in H.holds(I,tri,ks) if h['kind']=='ledge' and h['out']>=.02]; n=max((np.array(x,float) for x in ((1,0,0),(-1,0,0),(0,1,0),(0,-1,0))),key=lambda x:sum(h['len'] for h in _all if h['n']@x>.9)); side=np.cross((0,0,1),n); c=(m['p'].min(0)+m['p'].max(0))/2; z0=m['p'][:,2].min(); face=c+n*abs(np.ptp(m['p'],axis=0)@n)/2; hs=[h for h in _all if h['n']@n>.9]; print('side',n,'holds',len(hs))
rows=[]
for D,HH,F in ((9,800,760),(25,480,1738)):
    cam=face+n*D+side*D*.35; cam[2]=z0+1.7; at=face.copy(); at[2]=z0+(4.2 if D<20 else 4.5); v=View(cam,at,900*2,HH*2,F*2*(.9 if D<20 else .7)); v.house(n*.7+side*.6+np.array((0,0,1.0)))
    old,new=v.colour(0),v.colour(1); lay=v.strips(new,1. if D<=12 else 1.4); col=[down(x,2) for x in (old,new,lay)]; rows.append(np.concatenate([show(x) for x in col],1))
    INFO=[]; lum=[x@np.array((.2126,.7152,.0722)) for x in (old,new,lay)]; R=[]
    for h in hs:
        q=H.samples(h['a'],h['b'],.1)
        def at_(z,see=False):
            p=q+h['n']*.004-np.array((0,0,z))-v.cam; zz=p@v.f; x=(v.W/2+v.F*(p@v.r)/zz).astype(int); y=(v.H/2-v.F*(p@v.u)/zz).astype(int); ok=(x>=0)&(y>=0)&(x<v.W)&(y<v.H); ok[ok]&=see|(v.z[y[ok],x[ok]]>zz[ok]*.99-.12); return x,y,ok
        fr=min(h['front'],.3); band=[at_(z) for z in (.008,.016,.024)]; a=[np.concatenate(x) for x in zip(*band)]; e,g=at_(fr+.05),at_(-.12,True); lip=at_(.05 if fr>.08 else fr/2); ok=band[1][2]&e[2]&g[2]
        if ok.sum()>2:
            f=lambda l,k:l[k[1][np.resize(ok,len(k[1]))&k[2]],k[0][np.resize(ok,len(k[0]))&k[2]]].mean()+.003
            R.append([abs(np.log2(f(l,a)/f(l,e))) for l in lum]+[max(abs(np.log2(f(l,a)/f(l,k))) for k in ((e,g,lip) if fr>.08 else (e,g))) for l in lum]); INFO.append((h,[f(lum[1],k) for k in (a,e,g)],[f(lum[2],k) for k in (a,e,g)]))
    R=np.array(R)
    for name_,Q in (('against the wall below',R[:,:3]),('strongest border: below, above, on the front',R[:,3:])):
        print(f'{D:2d} m, {len(Q)} holds, {name_}: median stops installed {np.median(Q[:,0]):.2f}, new maps {np.median(Q[:,1]):.2f}, with layer {np.median(Q[:,2]):.2f}; weaker than installed: new maps {(Q[:,1]<Q[:,0]-.1).mean():.2f}, with layer {(Q[:,2]<Q[:,0]-.1).mean():.2f}; layer weakens {(Q[:,2]<Q[:,1]-.05).mean():.2f}, strengthens {(Q[:,2]>Q[:,1]+.05).mean():.2f}')
    if os.environ.get('WHY'):
        for (h,o,l),q in zip(INFO,R):
            if q[5]<q[3]-.1: print('   below installed',h['key'],h['wall'],'z',round(float(h['a'][2]),2),'stops installed/new/layer',np.round(q[3:],2))
            if q[5]<q[4]-.05: print('   weaker',h['key'],h['wall'],'z',round(float(h['a'][2]),2),'out',round(h['out'],2),'front',round(h['front'],2),'edge/below/above before',np.round(o,3),'after',np.round(l,3),'stops',np.round(q[3:],2))
Image.fromarray(np.concatenate(rows)).save(OUT)

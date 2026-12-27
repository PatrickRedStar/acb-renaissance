"""Персонажи: кожа с порами, ткань с плетением, кожаные вещи с зерном, металл с царапинами. people.py list | show ИМЯ... | all"""
import sys,os,re,collections,numpy as np; sys.path.insert(0,'ai_textures')
from ezio import rd,rs,gs,gr,nz,wr,lit,base,S,weave,leather,metal,P as EZ; from PIL import Image
T0=float(os.environ.get('SINCE','9e12')); DONE={k for v in EZ.values() for k in v[:3] if k}
def pairs():
    from covers import M
    N=collections.defaultdict(dict)
    for k,v in M.items():
        m=re.match(r'(.+?)_(DiffuseMap|NormalMap)$',v[0])
        if m: N[m[1]].setdefault(m[2],[]).append(k)
    o=[]
    for n,d in sorted(N.items()):
        if not re.match(r'C[A-Z]_|CHR|Universal|Char',n) or re.search(r'hair|Alpha|eye|lash|brow|beard|tile|camo',n,re.I): continue
        a=[k for k in d.get('NormalMap',[]) if os.path.exists(f'gfx/hd/{k:08x}.tex') and f'{k:08x}' not in DONE]; b=[k for k in d.get('DiffuseMap',[]) if os.path.exists(f'gfx/hd/{k:08x}.tex') and f'{k:08x}' not in DONE]
        if a and b: o.append((n,a[0],b))
    return o
def kind(n): return 'доспех' if re.search('armor|armour|helm|metal|sword|gun|weapon|shoulder|bracer|plate|shield|dager|jewel|bijoux',n,re.I) else 'кожаное' if re.search('boot|shoe|sandal|belt|pouch|glove|leather|bag',n,re.I) else 'кожа лица' if re.match(r'CR_[FM][A-Z]_',n) or re.search(r'head|face|hands?(_|$)|skin|bodypart|nude|torso|wolfman|(^|_)arms?(_|$|T)',n,re.I) else 'ткань'
def make(n,kn,T):
    q=kind(n); N,_=rd('%08x'%kn); sh=N.shape[:2]; D0,fd=rd('%08x'%T[0]); bx,by,_=base(N); u=sh[1]/2048; D=rs(D0[...,:3],sh).clip(0,255); L=D.mean(2)/255; lg=np.log(L+.05); sd=kn%997; mx,mn=D.max(2),D.min(2); sat=(mx-mn)/(mx+8); sk=np.clip(1-np.abs((D[...,0]-D[...,2])/(mx+8)-.42)*3.4,0,1)*np.clip((D[...,0]-D[...,1])/(mx+8)*7,0,1)*np.clip(L*4-.6,0,1); sk=gs(sk.astype(np.float32),5*u+1)      # телесный цвет
    if q=='кожа лица':
        p=nz(sh,.9,2.6,sd); por=-np.clip(p-.9,0,1.6)*.30+nz(sh,2.2,6,sd+1)*.16; h=(gs(lg,.8)-gs(lg,4*u+1)).clip(-.5,.5)*.45+por*.32*min(1,u*1.6); a=1.05; fu=np.ones(sh,np.float32)
    else:
        hp=(gs(lg,.8)-gs(lg,11*u+2)).clip(-.8,.8); me=np.clip(gs(((sat<.2)&(L>.36)).astype(np.float32),3*u+1)*2.2-.8,0,1) if q=='доспех' else np.zeros(sh,np.float32); W=weave(sh,max(5,8*u+1.5),sd); Q=leather(sh,sd+20); Z=metal(sh,sd+40); s0=1-sk.clip(0,1); live=np.clip(L*26-.4,0,1); cl=1. if q=='ткань' else .25; le=1. if q=='кожаное' else .55 if q=='доспех' else 0.
        h=live*s0*(hp*2.2*max(u,.25)**.5+(1-me)*(cl*W*.42+le*Q*.8)+me*Z*.5+nz(sh,18,70,sd+60)*.5*(1-me)); a=1.12; fu=1+s0*((1-me)*(cl*W.clip(-1.5,1.5)*.10+le*(Q-.1).clip(-1,1)*.15)+me*Z.clip(-1,1)*.08)
    gx,gy=gr(h.astype(np.float32)); tx,ty=bx*a-gx,by*a+gy; m=np.sqrt(tx*tx+ty*ty); k=np.where(m>1.5,(1.5+np.log1p((m-1.5).clip(0))*.3)/np.maximum(m,1e-6),1); tx,ty=tx*k,ty*k; z=1/np.sqrt(1+tx*tx+ty*ty); o=np.dstack([np.full(sh,255.),(ty*z+1)*127.5,(ty*z+1)*127.5,(tx*z+1)*127.5]); ds=[]
    if q!='кожа лица':
        for kk in T:
            E,f=rd('%08x'%kk); C=E[...,:3]; G=C*rs(np.asarray(fu,np.float32),E.shape[:2])[...,None]; G*=C.mean()/max(G.mean(),1); ds.append((kk,np.dstack([G,E[...,3]]).clip(0,255) if f!=b'DXT1' else G.clip(0,255),f))
    return q,(bx,by),(tx,ty),o,D,ds
def save(t):
    n,kn,kd=t
    try:
        if os.path.getmtime('gfx/hd/%08x.tex'%kn)>T0: return n,''
        x=make(n,kn,kd); [wr('%08x'%kk,g,f.decode()) for kk,g,f in x[5]]; wr('%08x'%kn,x[3],'DXT5'); return n,''
    except Exception as e: return n,repr(e)[:120]
if __name__=='__main__':
    P=pairs()
    if sys.argv[1]=='list': print(len(P),collections.Counter(kind(x[0]) for x in P)); [print(q,':',', '.join(x[0] for x in P if kind(x[0])==q)[:900]) for q in ('кожа лица','доспех','кожаное','ткань')]
    elif sys.argv[1]=='show':
        for i,w in enumerate(sys.argv[2:]):
            n,kn,kd=next(x for x in P if x[0]==w); q,a,b,o,D,ds=make(n,kn,kd); E=rs(ds[0][1][...,:3].astype(np.float32),D.shape[:2]).clip(0,255) if ds else D; h=min(D.shape[0],900); w_=min(D.shape[1],900); y=(D.shape[0]-h)//2; s=(slice(y,y+h),slice(0,w_)); Z=D.mean(2)*.25; Image.fromarray(np.hstack([lit(a[0][s],a[1][s],-1,D[s],Z[s],0),lit(b[0][s],b[1][s],-1,E[s],Z[s],0)])).save(S+f'ppl_{i}.jpg',quality=88); print(w,q,D.shape,len(kd))
    else:
        from multiprocessing import Pool
        with Pool(int(os.environ.get('NP','4'))) as p: r=[x for x in p.imap_unordered(save,P) if x[1]]
        print('готово',len(P),'с ошибкой',len(r),r[:5])

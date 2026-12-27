"""Камень, кирпич, дорога, черепица, дерево: рельеф с каждой щербинкой (из картинки цвета и фактуры материала) и чуть глубже цвет. stone.py show ИМЯ... — показ S/stone_N.jpg; stone.py all [N/M] — записать все (или часть N из M)."""
import sys,os,re,struct,pickle,collections,zlib,numpy as np; sys.path.insert(0,'ai_textures')
from ezio import rd,rs,gs,gr,nz,wr,lit,base,S; from PIL import Image
R=re.compile(r'wall|brick|bric_|stone|rock|ground|road|floor|tile|pave|cobble|slab|roof|plaster|marble|street|stair|column|pillar|arch|door|wood|plank|dirt|sand|concrete|ruin|trim|cornice|facade|cement|mosaic|path|mud|window|statue|props|house|church|build|bridge|fountain',re.I)
X=re.compile(r'^C[A-Z]_|^CHR|^Char|Univ|Ezio|Alpha|Background|Puddle|Painting|Fabric|Cloth|Hay|Grass|Leaf|Leaves|Flower|Tile_(Borgia|Medici|Pazzi|Pope|Savon|Forli)|_tile$|tile\d+$|Weapon|Sword|Horse|Water|Banner|Flag|Sky|Glass|Atlas|Fake|VEG|Tree|Bark',re.I)
def pairs():
    from covers import M
    N=collections.defaultdict(dict)
    for k,v in M.items():
        m=re.match(r'(.+?)_(DiffuseMap|NormalMap)$',v[0])
        if m: N[m[1]].setdefault(m[2],[]).append(k)
    o=[]
    for n,d in sorted(N.items()):
        if len(d.get('NormalMap',[]))>=1 and len(d.get('DiffuseMap',[]))>=1 and R.search(n) and not X.search(n):
            for i,kn in enumerate(sorted(d['NormalMap'])[:1]):
                if os.path.exists(f'gfx/hd/{kn:08x}.tex'): o.append((n,kn,[k for k in d['DiffuseMap'] if os.path.exists(f'gfx/hd/{k:08x}.tex')]))
    return [x for x in o if x[2]]
def kind(n): return 'дерево' if re.search('wood|plank|door|beam',n,re.I) else 'мрамор' if re.search('marble|statue|mosaic|sistine',n,re.I) else 'земля' if re.search('dirt|sand|mud|ground|pebble|path',n,re.I) else 'черепица' if re.search('roof',n,re.I) else 'камень'
def surf(kd,sh,sd):      # мелкая фактура, высота в точках
    f=nz(sh,.8,2.2,sd); p=nz(sh,1.6,4.5,sd+1); b=nz(sh,5,16,sd+2); pit=-np.clip(p-1.15,0,2)*.9
    return {'дерево':f*.10,'мрамор':f*.05+np.minimum(-np.clip(p-2,0,1)*.4,0),'земля':f*.30+np.clip(p-.7,0,2)*.75+b*.55,'черепица':f*.26+pit*.6+b*.35,'камень':f*.26+pit+b*.50}[kd]
def make(n,kn,kd,T=None):
    q=kind(n); N,fn=rd('%08x'%kn); sh=N.shape[:2]; D0,fd=rd('%08x'%kd); bx,by,_=base(N)
    sg=-1; u=sh[1]/2048; D=rs(D0[...,:3],sh).clip(0,255); L=D.mean(2)/255; lg=np.log(L+.05); fine=gs(lg,.7)-gs(lg,3.2*u+.8); mid=gs(lg,3.2*u+.8)-gs(lg,15*u+3)
    p,r=-(bx-bx.mean()),-sg*(by-by.mean()); fx,fy=np.fft.rfftfreq(sh[1])[None]*2*np.pi,np.fft.fftfreq(sh[0])[:,None]*2*np.pi; d=fx**2+fy**2; d[0,0]=1; H=np.fft.irfft2((-1j*fx*np.fft.rfft2(p)-1j*fy*np.fft.rfft2(r))/d,sh); Hm=gs(H,3.2*u+.8)-gs(H,15*u+3); c=float((Hm*mid).mean()/(Hm.std()*mid.std()+1e-9)); sm=np.clip(c*4,-1,1) if abs(c)>.04 else .25      # светлое выше или ниже: спрашиваем у родного рельефа
    A={'дерево':(2.6,3.0,1.2),'мрамор':(.9,1.0,1.1),'земля':(2.6,3.2,1.35),'черепица':(2.4,2.4,1.3),'камень':(2.6,3.0,1.35)}[q]; live=np.clip(L*20-.3,0,1); h=live*(fine.clip(-.7,.7)*A[0]+mid.clip(-.8,.8)*A[1]*sm*(.4+.6*u)+surf(q,sh,kn%997)*(.55+.45*u)*(.62+.42*nz(sh,45*u+8,150*u+30,kn%991)).clip(.12,1.25)*.72); gx,gy=gr(h.astype(np.float32)); tx,ty=bx*A[2]-gx,by*A[2]-sg*gy
    m=np.sqrt(tx*tx+ty*ty); k=np.where(m>1.6,(1.6+np.log1p((m-1.6).clip(0))*.4)/np.maximum(m,1e-6),1); tx,ty=tx*k,ty*k; z=1/np.sqrt(1+tx*tx+ty*ty); o=np.dstack([np.full(sh,255.),(ty*z+1)*127.5,(ty*z+1)*127.5,(tx*z+1)*127.5])
    DS=D0.shape[:2]; cav=h-gs(h.astype(np.float32),4); cav=rs((cav/(cav.std()+1e-6)).clip(-2.5,2.5).astype(np.float32),DS); ds=[]
    for kk in T or [kd]:
        E,f=rd('%08x'%kk)
        if E.shape[:2]!=DS: continue
        C=E[...,:3]; l=C.mean(2); lc=gs(l,1.2)-gs(l,9*DS[1]/2048+2); G=C*(1+.045*cav*(cav<0)*1.5+.045*cav*(cav>0))[...,None]+(lc*.22)[...,None]; G*=C.mean()/max(G.mean(),1); ds.append((kk,np.dstack([G,E[...,3]]).clip(0,255) if f!=b'DXT1' else G.clip(0,255),f))
    return q,c,(bx,by),(tx,ty),o,D,ds
def save(t):
    n,kn,kd=t
    try:
        if os.path.exists('gfx/hd_was/%08x.tex'%kn) and os.path.getmtime('gfx/hd/%08x.tex'%kn)>T0 and os.path.getmtime('gfx/hd/%08x.tex'%kd[-1])>T0: return n,''      # уже сделано в этот заход
        x=make(n,kn,kd[0],kd)
        if x is None: return n,'не тот формат'
        wr('%08x'%kn,x[4],'DXT5')
        for kk,g,f in x[6]: wr('%08x'%kk,g,f.decode())
        return n,''
    except Exception as e: return n,repr(e)[:120]
T0=float(os.environ.get('SINCE','9e12'))
if __name__=='__main__':
    P=pairs()
    if sys.argv[1]=='show':
        for i,w in enumerate(sys.argv[2:]):
            n,kn,kd=next(x for x in P if x[0]==w); q,c,a,b,o,D,ds=make(n,kn,kd[0]); h=min(D.shape[0],1000); w_=min(D.shape[1],1000); s=(slice(0,h),slice(0,w_)); E=rs(ds[0][1][...,:3].astype(np.float32),D.shape[:2]).clip(0,255); Z=D.mean(2)*.12; Image.fromarray(np.hstack([lit(a[0][s],a[1][s],-1,D[s],Z[s],0),lit(b[0][s],b[1][s],-1,E[s],Z[s],0)])).save(S+f'stone_{i}.jpg',quality=88); print(w,q,'связь %.2f'%c,D.shape,len(kd))
    elif sys.argv[1]=='list': print(len(P),collections.Counter(kind(x[0]) for x in P)); print(', '.join(x[0] for x in P)[:3000])
    else:
        from multiprocessing import Pool; a,b=map(int,sys.argv[2].split('/')) if len(sys.argv)>2 else (0,1); P=sorted(P,key=lambda x:0 if x[0][:3]=='RMA' else 1 if x[0][:3]=='GEN' or 'GEN' in x[0][:8] else 2 if x[0][:3]=='LGS' else 3 if x[0][:3]=='AC2' else 4)[a::b]; bad=0
        with Pool(int(os.environ.get('NP','4'))) as p:
            for i,(n,e) in enumerate(p.imap_unordered(save,P)):
                if e: bad+=1; print(n,e,flush=True)
        print('готово',len(P),'с ошибкой',bad)

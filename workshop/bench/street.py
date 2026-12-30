"""street.py LAB MAPS [X Y | KEY]: KEY puts the camera 4 m before a surface with that colour map and writes street-lip.bin.
 one real street of the game for rome.exe, scene city. Raw vertex and index buffers of every house around the
camera, their materials and maps (installed or new, at most 1024). Game data: only for the lab and the guest folder, never Git."""
import os,struct,sys
from pathlib import Path
import numpy as np
os.nice(19); T=Path(__file__).resolve().parent.parent; sys.path.insert(0,str(T/'holds'))
import holds as H, extract, json, shutil
lab,maps=Path(sys.argv[1]),Path(sys.argv[2]); KEY=int(sys.argv[3],16) if len(sys.argv)==4 else 0; at=np.array([float(x) for x in sys.argv[3:5]] if len(sys.argv)==5 else [-500.,-530.]); GAME=extract.GAME
R=110.; NEAR=45.                                                     # houses drawn, reach of the finest version
r=extract.index('DataPC_ACR_Rome'); X=r[extract.TEX]
key={v[0]:k for k,v in json.loads((extract.WORK/'night/names.json').read_text()).items()}
def pick(b):
    n=[X[t][0] for t in extract.ids(b,X)]; f=lambda w:next((key.get(x,'') for x in n if w in x),'')
    return f('Normal'),f('Diffuse')
sets={i:pick(b) for i,(_,b) in r[extract.SET].items()}
def material(a):
    n,b=r[extract.MAT].get(a,('',b'')); k=[sets[s] for s in extract.ids(b,r[extract.SET])]; k=[x for x in k if x[0] and x[1]]
    if not k or any(w in n.lower() for w in ('veg','leaf','plant','glass','fire','water','rope','cloth','decal')): return None
    two='Multi' in n and len(k)>1
    return tuple(int(x,16) for x in (k[0][0],k[0][1],*(k[1] if two else ('0','0'))))
def raw(b):
    st=b[0x2e]; n,=struct.unpack_from('<I',b,0x2f); q=0x33+32*n; g,=struct.unpack_from('<I',b,q); q+=4+32*g; size,=struct.unpack_from('<I',b,q); q+=4
    return st,b[q:q+size]
info={}
def look(i):
    if i not in info:
        try: m=extract.mesh(r[extract.MESH][i][1])
        except (ValueError,struct.error,IndexError,KeyError): info[i]=None; return None
        info[i]=m
    return info[i]
inst=[]; aim=None
if KEY:
    for name,M,ids,_ in H.index():
        i=next((i for i in ids if 'LOD0' in r[extract.MESH].get(i,('',))[0]),None); m=look(i) if i is not None else None
        if not m: continue
        for q,mt in zip(m['sub'],m['material'].tolist()):
            k=material(mt)
            if not k or KEY not in k[1::2]: continue
            t=(m['p']@M[:3,:3]+M[3,:3])[m['faces'][q[2]:q[2]+q[3]]]; g=np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0]); area=np.linalg.norm(g,axis=1); up=abs(g[:,2])<.5*area+1e-9
            if not up.any(): continue
            j=np.where(up,area,0).argmax(); n=(m['normal'][m['faces'][q[2]+j]][:,:3].mean(0)-127.)/127@M[:3,:3]; n[2]=0; n/=np.linalg.norm(n)+1e-9
            if aim is None or area[j]>aim[0]: aim=(area[j],t[j].mean(0),n,name)
    print('cornice',aim); at=aim[1][:2]
for name,M,ids,_ in H.index():
    d=np.linalg.norm(M[3,:2]-at)
    if d>R: continue
    lod={k:next((i for i in ids if f'LOD{k}' in r[extract.MESH].get(i,('',))[0]),None) for k in (0,1)}
    i=lod[0] if d<NEAR or lod[1] is None else lod[1]
    if i is not None and look(i) and lod[0] is not None: inst.append((M,i,lod[0]))
# ---- camera: a free place at eye height with a long view and walls near both sides ----
G=.5; N=int(160/G); occ=np.zeros((N,N),bool)
for M,i,_ in inst:
    m=look(i); p=m['p']@M[:3,:3]+M[3,:3]; t=p[m['faces']]; t=t[(t[:,:,2].min(1)<3)&(t[:,:,2].max(1)>.6)]
    if not len(t): continue
    for a in np.linspace(0,1,9):
        for c in np.linspace(0,1-a,7):
            q=t[:,0]*(1-a-c)+t[:,1]*a+t[:,2]*c; q=q[(q[:,2]>.4)&(q[:,2]<3)]; k=((q[:,:2]-at)/G+N/2).astype(int); k=k[((k>=0)&(k<N)).all(1)]; occ[k[:,1],k[:,0]]=True
def far(p,a,reach=60.):
    s=np.arange(.5,reach,.4); q=p+np.outer(s,(np.cos(a),np.sin(a))); k=((q-at)/G+N/2).astype(int); ok=((k>=0)&(k<N)).all(1); h=~ok; h[ok]=occ[k[ok,1],k[ok,0]]
    return s[h.argmax()] if h.any() else reach
best=(-1,)
for y in np.arange(-26,26,2.):
    for x in np.arange(-26,26,2.):
        p=at+(x,y); D=[far(p,a) for a in np.radians(np.arange(0,360,10))]
        if min(D)<2: continue
        for k in range(36):
            sides=[D[(k+9)%36],D[(k-9)%36]]; ahead=min(D[k],45)
            if D[k]<25 or max(sides)>9: continue
            s=ahead-1.5*sum(sides)
            if s>best[0]: best=(s,p,np.radians(10*k),D[k],sides)
assert KEY or best[0]!=-1,'no street here'
if KEY: best=(0,at,0.,0,0)
_,p,a,ahead,sides=best; eye=np.array([*p,1.9]); yaw=a+np.radians(9)       # a little towards one side: its facades carry the layers
fwd=np.array([np.cos(yaw)*np.cos(.17),np.sin(yaw)*np.cos(.17),np.sin(.17)]); right=np.array([fwd[1],-fwd[0],0]); right/=np.linalg.norm(right); up=np.cross(right,fwd)
if KEY:
    eye=aim[1]+aim[2]*4-(0,0,1.2); fwd=aim[1]-eye; fwd/=np.linalg.norm(fwd); right=np.array([fwd[1],-fwd[0],0]); right/=np.linalg.norm(right); up=np.cross(right,fwd)
print('eye',eye.round(1),'yaw',round(float(np.degrees(yaw))),'ahead',ahead,'sides',sides)
order=sorted({i for _,i,_ in inst}); used=set(); out=[]; tri=0
for i in order:
    m=info[i]; st,v=raw(r[extract.MESH][i][1]); sub=[]
    for q,mt in zip(m['sub'],m['material'].tolist()):
        k=material(mt)
        if k and q[3]: sub.append((int(q[0]),int(q[1]),int(q[2]),int(q[3]),*k)); used|={x for x in k if x}
    f=m['faces'].astype('<u2').tobytes(); out.append(struct.pack('<4I',st,len(v)//st,len(m['faces']),len(sub))+v+f+b'\0'*(-len(v+f)%4)+b''.join(struct.pack('<8I',*s) for s in sub))
inst.sort(key=lambda t:np.linalg.norm(t[0][3,:3]-eye)); body=b''
for M,i,_ in inst:
    body+=struct.pack('<I12f',order.index(i),*[M[c,k] for k in range(3) for c in range(4)]); tri+=len(info[i]['faces'])
used|={0x55b92664}
have=[]
def save(k,name,limit):
    s=next((f/name for f in (maps,GAME/'gfx_hd') if (f/name).exists()),None)
    if not s: return False
    b=s.read_bytes(); h=list(struct.unpack_from('<5I',b)); bs=8 if h[3]==0x31545844 else 16; q=20
    while max(h[1],h[2])>limit and h[4]>1: q+=(h[1]+3)//4*((h[2]+3)//4)*bs; h[1]=max(h[1]//2,1); h[2]=max(h[2]//2,1); h[4]-=1
    (lab/'scene').mkdir(exist_ok=True); (lab/'scene'/('%08x.tex'%k)).write_bytes(struct.pack('<5I',*h)+b[q:]); return True
for k in sorted(used):
    if save(k,'%08x.tex'%k,1024): have.append(k)
    w='w_%08x.tex'%k                                     # height maps of the walls, read by the module itself
    for f,g in ((maps,'gfx_r01'),(GAME/'gfx_hd','gfx_hd')):
        if (f/w).exists(): (lab/g).mkdir(exist_ok=True); shutil.copy(f/w,lab/g/w); break
for n in ('0b0e13b5.tex','f24cd70c.tex'):
    if (maps/n).exists(): shutil.copy(maps/n,lab/'gfx_r01'/n)
with open(lab/('street-lip.bin' if KEY else 'street.bin'),'wb') as f:
    f.write(struct.pack('<4I12f',0x31545453,len(order),len(inst),len(have),*eye,*right,*up,*fwd)+struct.pack(f'<{len(have)}I',*have)+body+b''.join(out))
print('houses and parts',len(inst),'meshes',len(order),'triangles',tri,'maps',len(have),'of',len(used),'bytes',(lab/('street-lip.bin' if KEY else 'street.bin')).stat().st_size)

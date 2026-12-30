"""Real hand holds of AC Brotherhood (engine class GuidanceSystem), read from the game archives. See README.md."""
import os, pickle, re, struct, sys, zlib
from pathlib import Path
import numpy as np
HERE=Path(__file__).resolve().parent; T=HERE.parent
sys.dont_write_bytecode=True
sys.path[:0]=[str(T/'archives')]
from extract import GAME, entries, chunks
crc=lambda s: zlib.crc32(s.encode())
P=lambda s: struct.pack('<I',crc(s))
ENTITY,GROUP=crc('Entity'),crc('EntityGroup')
GS,GO,MI,EN=P('GuidanceSystem'),crc('GuidanceObject'),P('MeshInstanceData'),P('Entity')

def system(b,g):
    """One GuidanceSystem: vertices (m, entity space), and per edge a, b, type, front normal n, top normal up."""
    one,n=struct.unpack_from('<BI',b,g+4); q=g+9; rows=[]
    for _ in range(n):
        if struct.unpack_from('<I',b,q+4)[0]!=GO: raise ValueError('not a GuidanceObject')
        rows.append(struct.unpack_from('<BIII8h',b,q+8)); q+=37
    m,=struct.unpack_from('<I',b,q)
    v=(np.frombuffer(b,'<u2',m,q+4).reshape(-1,3).astype('f4')-32768)/200
    r=np.array(rows,'f4').reshape(-1,12)
    e=r[:,2:4].astype(int)
    if len(e) and e.max()>=len(v): raise ValueError('edge index')
    n,u=r[:,4:7]/510,r[:,8:11]/510                # the two faces that meet in the edge, in either order
    k=(n[:,2]>u[:,2])[:,None]
    return dict(v=v,e=e,n=np.where(k,u,n),up=np.where(k,n,u),type=r[:,1].astype(int))

def index(forge='DataPC_ACR_Rome'):
    """[(entity name, 4x4 world matrix (rows, translation last), [mesh ids], system)] for every entity with holds."""
    cache=HERE/(forge+'.holds.pkl')
    if cache.exists(): return pickle.loads(cache.read_bytes())
    os.nice(19); out=[]; bad=0
    f,ent,_=entries(str(GAME/(forge+'.forge')))
    for o,i,s in ent:
        f.seek(o); raw=f.read(0x1b8+s)
        if raw[:8]!=b'FILEDATA': continue
        c=chunks(raw)
        if len(c)<2: continue
        h,d=c[0][1],c[1][1]; q=0
        for k in range(struct.unpack_from('<H',h)[0]):
            rid,sz=struct.unpack_from('<II',h,2+10*k); t,_,nl=struct.unpack_from('<III',d,q)
            if t in (ENTITY,GROUP):
                b=d[q:q+sz]; name=b[12:12+nl].decode('latin1')
                # An entity body: crc, 1 byte, matrix. A group holds several of them.
                heads=[]
                for m in re.finditer(re.escape(EN),b[4:]):
                    p=m.start()+4
                    if p+70>len(b): continue
                    M=np.frombuffer(b,'<f4',16,p+5).reshape(4,4)
                    if np.isfinite(M).all() and abs(M[3,3]-1)<1e-3 and not M[:3,3].any(): heads.append((p,M.copy()))
                for j,(p,M) in enumerate(heads):
                    body=b[p:heads[j+1][0] if j+1<len(heads) else len(b)]; g=body.find(GS)
                    if g<0: continue
                    try: s2=system(body,g)
                    except (ValueError,struct.error): bad+=1; continue
                    ids=[struct.unpack_from('<I',body,m.end()+1)[0] for m in re.finditer(re.escape(MI),body[:-8])]
                    if len(s2['e']): out.append((name,M,ids,s2))
            q+=sz
    print('entities with holds',len(out),'unreadable',bad)
    cache.write_bytes(pickle.dumps(out)); return out

# ---- one mesh ----
NAMES={1:'ledge',3:'ladder',4:'pole',7:'horse',12:'boat',13:'haystack'}
_mesh=None
def mesh(i):
    """Any game mesh by id: triangles (n,3,3) and the colour map key of each."""
    import extract, json
    global _mesh
    if _mesh is None:
        r=extract.index('DataPC_ACR_Rome')
        key={v[0]:k for k,v in json.loads((extract.WORK/'night/names.json').read_text()).items()}
        X=r[extract.TEX]
        st={i:next((key.get(X[t][0],'') for t in extract.ids(b,X) if 'Diffuse' in X[t][0]),'') for i,(_,b) in r[extract.SET].items()}
        _mesh=r,st,{}
    r,st,mk=_mesh; m=extract.mesh(r[extract.MESH][i][1]); k=[]
    for a in m['material'].tolist():
        if a not in mk: mk[a]=next((st[s] for s in extract.ids(r[extract.MAT].get(a,('',b''))[1],r[extract.SET]) if st.get(s)),'')
        k.append(mk[a])
    f=np.zeros(len(m['faces']),'U8')
    for q,c in zip(m['sub'],k): f[q[2]:q[2]+q[3]]=c
    return r[extract.MESH][i][0],m['p'][m['faces']].astype('f4'),f

def ray(o,d,t,far=1e3):
    """Nearest hit distance of rays o,d (n,3) with triangles t (m,3,3), and its triangle, -1 for none. Both sides count."""
    D=np.full(len(o),far,'f4'); I=np.full(len(o),-1)
    if not len(t): return D,I
    a,e,f=t[:,0],t[:,1]-t[:,0],t[:,2]-t[:,0]
    for s in range(0,len(o),200):
        p,q=o[s:s+200,None],d[s:s+200,None]; h=np.cross(q,f[None]); det=(e*h).sum(-1); ok=abs(det)>1e-9; inv=1/np.where(ok,det,1)
        w=p-a; u=(w*h).sum(-1)*inv; c=np.cross(w,e[None]); v=(q*c).sum(-1)*inv; z=(f*c).sum(-1)*inv
        z=np.where(ok&(u>=-1e-5)&(v>=-1e-5)&(u+v<=1.00001)&(z>1e-4),z,far); j=z.argmin(1); z=z[np.arange(len(z)),j]
        D[s:s+200]=z; I[s:s+200]=np.where(z<far,j,-1)
    return D,I

def near(t,lo,hi):
    return t[((t.max(1)>=lo)&(t.min(1)<=hi)).all(1)]

def samples(a,b,step=.1):
    n=max(1,int(np.ceil(np.linalg.norm(b-a)/step))); return a+(b-a)*((np.arange(n)+.5)/n)[:,None]

_by=None
def holds(i,tri=None,key=None):
    """Holds of mesh i (its own space, metres). out = how far the edge stands before the wall 25 cm below it,
    front = height of its front face. Only ledges (level, top face up, front face upright) and poles, ropes, ladders."""
    global _by
    if _by is None:
        _by={}
        for name,M,ids,s in index():
            for k in ids: _by.setdefault(k,s)
    s=_by.get(i)
    if s is None: return []
    if tri is None: _,tri,key=mesh(i)
    res=[]
    for (a,b),n,u,t in zip(s['e'],s['n'],s['up'],s['type']):
        A,B=s['v'][a],s['v'][b]; L=float(np.linalg.norm(B-A))
        if t==1 and (u[2]<.6 or abs(n[2])>.5 or L<.1 or abs(B[2]-A[2])>.35*L): continue
        n=n*(1,1,0); n=n/(np.linalg.norm(n)+1e-9)
        h=dict(a=A,b=B,n=n.astype('f4'),kind=NAMES.get(int(t),str(t)),len=L,out=0.,front=0.,key='',wall='')
        if t==1:
            c=near(tri,np.minimum(A,B)-1.2,np.maximum(A,B)+1.2); k=near_keys(tri,key,np.minimum(A,B)-1.2,np.maximum(A,B)+1.2)
            m=samples(A,B,.25); z=np.array([.03,.06,.1,.15,.2,.25,.35,.5]); P=(m[:,None]+n*.3-np.array([0,0,1])*z[:,None]).reshape(-1,3)
            d,j=ray(P.astype('f4'),np.broadcast_to(-n,P.shape).astype('f4'),c,2.); d=np.median(d.reshape(len(m),-1)-.3,0)
            h['out']=round(float(min(d[5],1.)),3); h['front']=float(next((x for x,y in zip(z,d) if y>.03),.6))
            j=j.reshape(len(m),-1)
            for name,g in (('key',j[:,0]),('wall',j[:,5])):        # maps of the front face and of the wall 25 cm below
                g=g[g>=0]
                if len(g): v,q=np.unique(k[g],return_counts=True); h[name]=str(v[q.argmax()])
        res.append(h)
    return res

def near_keys(t,k,lo,hi):
    return k[((t.max(1)>=lo)&(t.min(1)<=hi)).all(1)]

# ---- the check ----
_e=np.radians([15,35,55]); _z=np.radians([-45,0,45])
def eyes(n):
    """Directions from a hold to a player in the street: three heights, three sides."""
    s=np.cross((0,0,1),n); return np.array([(n*np.cos(z)+s*np.sin(z))*np.cos(e)-np.array((0,0,1))*np.sin(e) for e in _e for z in _z],'f4')

def covered(h,part,tri,soft=False):
    """Share of the hold hidden by part (m,3,3). Counts sample points of the edge and its front face that the player saw
    from at least two of nine directions and now sees from fewer than half of them.
    soft (ivy, cloth): a hidden point is forgiven where the cover itself bulges over the hold."""
    if h['kind']!='ledge' or not len(part): return 0.
    lo,hi=np.minimum(h['a'],h['b']),np.maximum(h['a'],h['b'])
    p=near(part,lo-1.5,hi+1.5)
    if not len(p): return 0.
    m=samples(h['a'],h['b']); n=h['n']; E=eyes(n); c=near(tri,lo-3,hi+3)
    P=np.concatenate([m+n*.012,m+n*.012-(0,0,min(.04,h['front']*.5))]).astype('f4')
    o=np.repeat(P,9,0); d=np.tile(E,(len(P),1))
    was=(ray(o,d,c,3.)[1]<0).reshape(2,len(m),9).any(0); now=was&(ray(o,d,p,3.)[1]<0).reshape(2,len(m),9).any(0)
    seen=was.sum(1)>=2; hid=seen&(now.sum(1)<.5*was.sum(1))
    if soft and hid.any(): hid&=~bulge(h,m,p)
    return float(hid.sum()/max(1,seen.sum())) if seen.any() else 0.

def bulge(h,m,p):
    """Does the cover stand out at the hold against itself 25-45 cm below it: at least 4 cm and half of the hold's own depth."""
    n=h['n']; z=lambda q:np.array([[0,0,-x] for x in q])
    def face(q):
        P=(m[:,None]+n*1.2+z(q)).reshape(-1,3).astype('f4'); d,j=ray(P,np.broadcast_to(-n,P.shape).astype('f4'),p,2.)
        return np.where(j<0,np.nan,1.2-d).reshape(len(m),-1)
    with np.errstate(all='ignore'):
        import warnings; warnings.simplefilter('ignore')
        a=np.nanmax(face((-.04,0,.04)),1); b=np.nanmedian(face((.25,.35,.45)),1)
    b=np.where(np.isnan(b),-h['out'],b)               # cover ends at the hold: the wall below is the background
    return np.nan_to_num(a-b,nan=0)>=max(.04,.5*h['out'])

def false_hold(part,hs,tri,low=.4):
    """Does one closed part look like a support that is not there: an upward face at least 15 cm along the wall and 3 cm deep,
    standing 3 cm before the wall, more than 20 cm away from every real hold. Returns (z, width, depth) or None."""
    g=np.cross(part[:,1]-part[:,0],part[:,2]-part[:,0]); l=np.linalg.norm(g,axis=1); u=part[abs(g[:,2])>.7*(l+1e-12)]; u=u[l[abs(g[:,2])>.7*(l+1e-12)]>1e-7]
    if not len(u): return None
    top=u[:,:,2].mean(1); q=u[top>top.max()-.03].reshape(-1,3); z=float(q[:,2].max())
    if z<low: return None
    c=q.mean(0); w=q[:,:2]-c[:2]; e,V=np.linalg.eigh(w.T@w); r=np.ptp(w@V,axis=0); depth,width=sorted(r.tolist())
    if width<.15 or depth<.03: return None
    for h in hs:
        A,B=h['a'],h['b']; t=np.clip((c-A)@(B-A)/((B-A)@(B-A)+1e-9),0,1); x=A+(B-A)*t
        if np.linalg.norm(x[:2]-c[:2])<max(.35,width*.5+.1) and abs(x[2]-z)<.2: return None
    return z,width,depth

def supports(out=HERE/'supports.tsv'):
    """Every hold of every LOD0 mesh, one line each."""
    import extract
    index(); holds(0); n=0
    with open(out,'w') as f:
        f.write('mesh\tname\tkind\tax\tay\taz\tbx\tby\tbz\tnx\tny\tlength\tout\tfront\tkey\twall\n')
        for i in list(_by):
            try: name,tri,key=mesh(i)
            except (ValueError,struct.error,IndexError,KeyError): continue
            if 'LOD0' not in name: continue
            for h in holds(i,tri,key):
                f.write('\t'.join([str(i),name,h['kind'],*('%.3f'%x for x in (*h['a'],*h['b'],*h['n'][:2],h['len'],h['out'],h['front'])),h['key'],h['wall']])+'\n'); n+=1
    print('supports',n)

if __name__=='__main__': supports()

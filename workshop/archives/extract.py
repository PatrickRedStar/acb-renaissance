"""Read-only: game archive -> whole meshes that use given diffuse keys. See README.md."""
import collections, json, os, pickle, struct, sys
from pathlib import Path
import numpy as np
HERE=Path(__file__).resolve().parent; WORK=HERE.parent
sys.dont_write_bytecode=True
sys.path.insert(0,str(HERE))
from forge import entries
from datafile import chunks
GAME=Path(__import__('os').environ.get('ACB_GAME') or Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood')
TEX,SET,MAT,MESH=0xa2b7e917,0xd70e6670,0x85c817c3,0x415d9568

def index(forge):
    cache=HERE/(forge+'.pkl')
    if cache.exists(): return pickle.loads(cache.read_bytes())
    out={t:{} for t in (TEX,SET,MAT,MESH)}
    f,e,_=entries(str(GAME/(forge+'.forge')))
    for o,i,s in e:
        f.seek(o); raw=f.read(0x1b8+s)
        if raw[:8]!=b'FILEDATA': continue
        c=chunks(raw)
        if len(c)<2: continue
        h,d=c[0][1],c[1][1]; q=0
        for k in range(struct.unpack_from('<H',h)[0]):
            rid,sz=struct.unpack_from('<II',h,2+10*k); t,_,nl=struct.unpack_from('<III',d,q)
            if t in out: out[t][rid]=(d[q+12:q+12+nl].decode('latin1'),b'' if t==TEX else d[q+12+nl:q+sz])
            q+=sz
    cache.write_bytes(pickle.dumps(out)); return out

def ids(blob,known):
    """Known resource ids in the order in which they occur."""
    found=[]; i=0
    while i+4<=len(blob):
        k,=struct.unpack_from('<I',blob,i)
        if k in known: found.append(k); i+=4
        else: i+=1
    return found

def mesh(b):
    st=b[0x2e]; n,=struct.unpack_from('<I',b,0x2f); q=0x33
    subs=[struct.unpack_from('<8I',b,q+32*k) for k in range(n)]; q+=32*n
    groups,=struct.unpack_from('<I',b,q); q+=4+32*groups; size,=struct.unpack_from('<I',b,q); q+=4
    if st not in (20,24) or size%st: raise ValueError(f'vertex stride {st}')
    v=np.frombuffer(b,'u1',size,q).reshape(-1,st); q+=size+4
    nf=max(s[5]//3+s[6] for s in subs); ix=np.frombuffer(b,'<u2',nf*3,q).reshape(-1,3); q+=nf*6
    if ix.max()>=len(v): raise ValueError('index out of range')
    # The last table: one (u16 1, u32 material) per submesh.
    t=b[q:]; end=len(t)-t[::-1].find(b'\1',0)-1; best=None
    for e in range(len(t)-6*n,-1,-1):
        if all(t[e+6*k:e+6*k+2]==b'\1\0' for k in range(n)): best=e; break
    mats=[struct.unpack_from('<I',t,best+6*k+2)[0] for k in range(n)] if best is not None else [0]*n
    s=v[:,:8].copy().view('<i2').astype('f4')
    return dict(p=s[:,:3]*np.abs(s[:,3:])*3.81481368e-6,sign=np.where(s[:,3]<0,-1,1).astype('i1'),
        normal=v[:,8:12],tangent=v[:,12:16],color=v[:,16:20] if st==24 else np.full((len(v),4),255,'u1'),
        uv=v[:,st-4:].copy().view('<i2').astype('f4')*(16/32767),faces=ix,
        sub=np.array([(s[2],s[4],s[5]//3,s[6]) for s in subs]),material=np.array(mats,'u4'),stride=st)

if __name__=='__main__':
    os.nice(19)
    keys=[k.lower() for k in sys.argv[1:] if not k.startswith('--')]
    forge=next((a[8:] for a in sys.argv if a.startswith('--forge=')),'DataPC_ACR_Rome')
    data=HERE/'data'; data.mkdir(exist_ok=True)
    names=json.loads((WORK/'night/names.json').read_text())
    key=collections.defaultdict(str,{v[0]:k for k,v in names.items()})
    r=index(forge)
    tex_of={i:next((key[r[TEX][t][0]] for t in ids(b,r[TEX]) if 'Diffuse' in r[TEX][t][0]),'') for i,(_,b) in r[SET].items()}
    mat={i:(name,next((tex_of[s] for s in ids(b,r[SET]) if tex_of[s]),'')) for i,(name,b) in r[MAT].items()}
    want={i for i,(_,k) in mat.items() if k in keys}
    print('materials:',sorted({mat[i][0] for i in want}))
    pats=[struct.pack('<I',i) for i in want]; done=bad=0
    for rid,(name,b) in r[MESH].items():
        if not any(p in b for p in pats): continue
        try: m=mesh(b)
        except (ValueError,struct.error,IndexError) as e: bad+=1; print('skip',name,e); continue
        m['material_name']=np.array([mat.get(i,('',''))[0] for i in m['material']])
        m['key']=np.array([mat.get(i,('',''))[1] for i in m['material']])
        np.savez(data/f"{name.replace('/','_')}.{rid}.npz",**m); done+=1
    print('meshes',done,'skipped',bad)

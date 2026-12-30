"""Every placed entity with meshes in Rome: name, world matrix, mesh ids. Game data: stays in the scratch folder."""
import sys,pickle,struct,re,os,numpy as np
sys.dont_write_bytecode=True;os.nice(19)
T=__import__('os').path.abspath(__file__+'/../../../..')+'/workshop/'
sys.path[:0]=[T+'archives'];from extract import GAME,entries,chunks,index
import zlib;crc=lambda s:zlib.crc32(s.encode());P=lambda s:struct.pack('<I',crc(s))
ENTITY,GROUP=crc('Entity'),crc('EntityGroup');MI,EN=P('MeshInstanceData'),P('Entity')
forge='DataPC_ACR_Rome';f,ent,_=entries(str(GAME/(forge+'.forge')));out=[]
for o,i,s in ent:
    f.seek(o);raw=f.read(0x1b8+s)
    if raw[:8]!=b'FILEDATA': continue
    c=chunks(raw)
    if len(c)<2: continue
    h,d=c[0][1],c[1][1];q=0
    for k in range(struct.unpack_from('<H',h)[0]):
        rid,sz=struct.unpack_from('<II',h,2+10*k);t,_,nl=struct.unpack_from('<III',d,q)
        if t in(ENTITY,GROUP):
            b=d[q:q+sz];name=b[12:12+nl].decode('latin1');heads=[]
            for m in re.finditer(re.escape(EN),b[4:]):
                p=m.start()+4
                if p+70>len(b): continue
                M=np.frombuffer(b,'<f4',16,p+5).reshape(4,4)
                if np.isfinite(M).all() and abs(M[3,3]-1)<1e-3 and not M[:3,3].any(): heads.append((p,M.copy()))
            for j,(p,M) in enumerate(heads):
                body=b[p:heads[j+1][0] if j+1<len(heads) else len(b)]
                ids=[struct.unpack_from('<I',body,m.end()+1)[0] for m in re.finditer(re.escape(MI),body[:-8])]
                if ids: out.append((name,M,ids))
        q+=sz
pickle.dump(out,open(__import__('os').path.abspath(__file__+'/../../../..')+'/workshop/attic/props/scene.pkl','wb'));print(len(out))

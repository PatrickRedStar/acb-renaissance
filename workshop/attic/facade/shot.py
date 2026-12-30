"""shot.py CLONE MESHNAME SKIN OUT.png WINDOW DIST SIDE [WINDOW DIST SIDE ...]: windows of a real house with its details, own CPU light."""
import subprocess,sys,struct,numpy as np
from PIL import Image
import holds as H, tone
C,NAME,SK,OUT=sys.argv[1:5]; R='run/'
run=lambda *a:subprocess.run([*map(str,a)],check=True,capture_output=True).stdout
i=next(int(l.split()[0],16) for l in open(R+'all.txt') if l.split()[1]==NAME)
run('clang','-O2','-Wno-everything','-I'+C,'geo.c','-lm','-o',R+'geo'); run('clang','-O2','-Wno-everything','draw.c','-lm','-o',R+'draw')
W=run(R+'geo',R+'all.in','%08x'%i,SK,R+'g.bin').decode().splitlines(); print('\n'.join(W))
s=tone.Skin(i); M=tone.Maps('../../textures-first/maps',size=1024); keys=sorted(set(s.key.tolist())); at=[469065,0] and ['469065ea','b662d5f2'][int(SK)]
keys=[k for k in dict.fromkeys(keys+[at])]; tx=[M(k) if k else None for k in keys]; tx=[np.full((1,1,3),.3,'f4') if t is None else t.astype('f4') for t in tx]
D=np.dtype([('p','<f4',9),('uv','<f4',6),('t','<i4'),('c','<f4',3)]); a=np.zeros(len(s.tri),D); a['p']=s.tri.reshape(-1,9); a['uv']=s.uv.reshape(-1,6); a['t']=[keys.index(k) for k in s.key]; a['c']=1
b=open(R+'g.bin','rb').read(); so,n=struct.unpack_from('<2i',b); q=np.frombuffer(b,'<f4',n*32,8).reshape(n,4,8)[:,[[0,1,2],[0,2,3]]].reshape(-1,3,8); d=np.zeros(len(q),D); d['p']=q[:,:,:3].reshape(-1,9); d['uv']=q[:,:,3:5].reshape(-1,6); d['t']=keys.index(at); d['c']=q[:,0,5:]; d['t'][2*so:]=-1; d['c'][2*so:]=np.array(d['c'][2*so:])**2.2*.8
t=np.concatenate([a,d])
with open(R+'t.bin','wb') as f:
    f.write(struct.pack('<i',len(t))+t.tobytes()+struct.pack('<i',len(tx)))
    for x in tx: f.write(struct.pack('<2i',x.shape[1],x.shape[0])+x.tobytes())
ims=[]
for w,dist,side in np.array(sys.argv[5:],float).reshape(-1,3):
    v=W[int(w)].split(); o=np.array(v[2:5],float); n=np.array([float(v[6]),float(v[7]),0]); r=np.cross((0,0,1),n); c=o+(0,0,.2); cam=c+n*dist+r*dist*side; cam[2]=max(1.7,o[2]-dist*.35)
    b=run(R+'draw',R+'t.bin',1400,1200,1500 if dist<8 else 1900,*cam,*c); from io import BytesIO; ims.append(Image.open(BytesIO(b)).resize((700,600),Image.LANCZOS))
im=Image.new('RGB',(700*len(ims),600)); [im.paste(x,(700*k,0)) for k,x in enumerate(ims)]; im.save(OUT)

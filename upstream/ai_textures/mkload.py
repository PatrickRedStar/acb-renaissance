"""mkload.py ПАПКА N [вид] — выборка новых пар для gfx/loadtest.c: родные байты из архивов игры (crc обязан сойтись) и готовые .tex."""
import os,sys,struct,zlib,pickle,random,shutil,collections; os.environ["AC"]="acb"; sys.path.insert(0,"ai_textures")
from forge import entries; from datafile import chunks; from repack import *
D_,N=sys.argv[1],int(sys.argv[2]); R=pickle.load(open("ai_textures/work_v5/rest.pkl","rb")); M=pickle.load(open("ai_textures/work_v5/meta.pkl","rb")); ks=[k for k in M if os.path.exists(f"gfx/hd/{k:08x}.tex")]; ks=[k for k in ks if not os.environ.get("KEYS") or f"{k:08x}" in open(os.environ["KEYS"]).read().split()]; random.seed(int(sys.argv[3]) if len(sys.argv)>3 else 1)
g=collections.defaultdict(list); [g[(M[k][5],M[k][3],M[k][4]==1)].append(k) for k in ks]; pick=[]; [random.shuffle(v) for v in g.values()]
while len(pick)<N and any(g.values()): pick+=[v.pop() for v in g.values() if v]      # поровну от каждого вида, формата и наличия мипов
BIG=float(os.environ.get("BIG",0))*1e9      # BIG=5: самые большие текстуры, пока не наберётся 5 ГБ
if BIG:
    ks.sort(key=lambda k:-os.path.getsize(f"gfx/hd/{k:08x}.tex")); s=0; pick=[]
    for k in ks:
        if s>BIG: break
        s+=os.path.getsize(f"gfx/hd/{k:08x}.tex"); pick.append(k)
    N=len(pick); print("выбрано ГБ",round(s/1e9,2))
by=collections.defaultdict(list); [by[(R[k][5],R[k][6])].append(k) for k in pick[:N]]; FM={0:21,2:0x31545844,3:0x31545844,4:0x33545844,5:0x35545844}; o=[]; idx={}; os.makedirs(D_+"/gfx_hd",exist_ok=True)
for fn in sorted({x[0] for x in by}):
    f,e,_=entries("backup_brotherhood/"+fn); at={t[1]:(t[0],t[2]) for t in e}
    for (a,i),v in by.items():
        if a!=fn: continue
        f.seek(at[i][0]); d=chunks(f.read(0x1b8+at[i][1]))[1][1]
        for k in v:
            n,w,h,fm,mp=R[k][:5]; r=d[R[k][7]:R[k][7]+R[k][8]]; b,*_=parse(r); z=w*h*4 if fm==0 else ((w+3)//4)*((h+3)//4)*(8 if fm in (2,3) else 16); raw=r[b+D:b+D+z]; assert zlib.crc32(raw)==k,(hex(k),n)
            p=f"gfx/hd/{k:08x}.tex"; W2,H2=struct.unpack_from("<2I",open(p,"rb").read(12),4); o.append(struct.pack("<8I",k,w,h,FM[fm],mp,z,W2,H2)+raw); idx[k]=k; (os.path.exists(D_+"/gfx_hd/"+os.path.basename(p)) or os.link(p,D_+"/gfx_hd/"+os.path.basename(p))) if BIG else shutil.copy(p,D_+"/gfx_hd/")
open(D_+"/load.bin","wb").write(struct.pack("<I",len(o))+b"".join(o)); open(D_+"/gfx_hd/index.bin","wb").write(b"".join(struct.pack("<2I",k,k) for k in sorted(idx))); print("выбрано",len(o))

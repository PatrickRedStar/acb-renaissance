"""Все шейдеры D3D9 из архивов игры -> папка/<fnv>.ps|.vs (имя как у прослойки). allshaders.py ПАПКА архив..."""
import sys,os,struct,time; os.nice(19); sys.path.insert(0,'ai_textures')
import numpy as np
from forge import entries
from datafile import chunks
from multiprocessing import Pool
SIG={b'\x00\x03\xff\xff':'ps',b'\x00\x03\xfe\xff':'vs'}
def shader(b,o):      # длина в словах, если с o начинается целый шейдер
    n=len(b); p=o+4; k=0
    while p+4<=n and k<9000:
        t=struct.unpack_from('<I',b,p)[0]; op=t&0xFFFF
        if op==0xFFFF: return (p+4-o)//4 if t==0xFFFF and k>2 else 0
        if op==0xFFFE: p+=4*(1+(t>>16&0x7FFF)); continue
        if op>0x60 and op not in(0xFFFD,): return 0
        if t>>31: return 0
        p+=4*(1+(t>>24&15)); k+=1
    return 0
def fnv(b):
    h=2166136261
    for x in b: h=((h^x)*16777619)&0xFFFFFFFF
    return h
def find(b,S):
    for sig,ext in SIG.items():
        i=b.find(sig)
        while i>=0:
            n=shader(b,i)
            if n>8: S.setdefault((ext,bytes(b[i:i+4*n])),0); i=b.find(sig,i+4*n)
            else: i=b.find(sig,i+1)
def one(a):
    p,part,np_=a; S={}; bad=0; f,e,_=entries(p)
    for j,(o,i,s) in enumerate(e):
        if j%np_!=part: continue
        f.seek(o); r=f.read(0x1b8+s)
        try: C=chunks(r)
        except Exception: bad+=1; find(r,S); continue
        for c in C: find(c[1] if isinstance(c,tuple) else c,S)
    f.close(); return p,len(e),bad,list(S)
if __name__=='__main__':
    out=sys.argv[1]; os.makedirs(out,exist_ok=True); A=[(p,k,4) for p in sys.argv[2:] for k in range(4)]; t=time.time(); new={}
    with Pool(4) as P:
        for p,n,bad,S in P.imap_unordered(one,A):
            for ext,b in S:
                q=f'{out}/{fnv(b):08x}.{ext}'
                if not os.path.exists(q): open(q,'wb').write(b); new[ext]=new.get(ext,0)+1
            print(os.path.basename(p),'записей',n,'не разобрано',bad,'шейдеров',len(S),'| всего новых',new,'%.0f с'%(time.time()-t),flush=True)

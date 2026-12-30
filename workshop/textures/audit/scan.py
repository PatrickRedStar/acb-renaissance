"""scan.py КАРТЫ : наши карты против HD-набора. Шов: перепад через край, делённый на обычный перепад соседних рядов (плитка игры сходится, наша нет). Уровни: насколько средний цвет и пестрота уровня отличаются от уменьшенного предыдущего (видно полосой на земле). -> report.tsv"""
import sys,os,io,struct,json
for v in('OPENBLAS_NUM_THREADS','OMP_NUM_THREADS'): os.environ[v]='1'
import numpy as np; from PIL import Image; from pathlib import Path; from concurrent.futures import ProcessPoolExecutor
D=Path(__file__).resolve().parent; HD=Path(__import__('os').environ.get('ACB_GAME') or Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood')/'gfx_hd'; IN=Path(sys.argv[1]) if len(sys.argv)>1 else D/'../../build14i/maps'
N=json.load(open(D/'../../night/names.json'))
def pic(f,w,h,p): return np.asarray(Image.open(io.BytesIO(struct.pack('<4s7I44x2I4s5I4I4x',b'DDS ',124,0x81007,h,w,0,0,1,32,4,f,0,0,0,0,0,0x1000,0,0,0)+p)).convert('RGBA')).astype('f4')
def soft(a):      # шов в местах длиной 9 точек: стык против 99,5 % обычных соседних рядов
    k=np.ones(9)/9; r=[]
    for b in (a,a.swapaxes(0,1)):
        s=lambda p,q: np.abs(np.convolve((p-q).mean(-1),k,'valid')).mean()
        r.append(float(s(b[0],b[-1])/max(np.percentile([s(b[i],b[i+1]) for i in range(8,len(b)-9,max(1,len(b)//256))],99),.3)))
    return r
def levels(b):
    w,h,f,n=struct.unpack('<2I4sI',b[4:20]); q=20
    for l in range(n): x,y=max(w>>l,1),max(h>>l,1); c=x*y if f==b'2\0\0\0' else ((x+3)//4)*((y+3)//4)*(8 if f==b'DXT1' else 16); yield np.repeat(np.frombuffer(b[q:q+c],'u1').reshape(y,x,1),4,2).astype('f4') if f==b'2\0\0\0' else pic(f,x,y,b[q:q+c]); q+=c
def seam(a): return soft(a[...,:3])
def one(p):
    try:
        L=[x for x in levels(p.read_bytes()) if min(x.shape[:2])>=8]; a=L[0]; q=HD/p.name; s=seam(a); o=seam(next(levels(q.read_bytes()))) if q.exists() else (9,9)
        dc=dv=0
        for u,v in zip(L,L[1:]):
            m=u[:u.shape[0]//2*2,:u.shape[1]//2*2].reshape(u.shape[0]//2,2,u.shape[1]//2,2,4).mean((1,3))
            if m.shape!=v.shape: continue
            dc=max(dc,float(np.abs(m[...,:3].mean((0,1))-v[...,:3].mean((0,1))).max())); dv=max(dv,abs(float(v[...,:3].std()/max(m[...,:3].std(),1)-1)))
        return p.stem,N.get(p.stem,'?') if isinstance(N,dict) else '?',a.shape[1],a.shape[0],*s,*o,dc,dv
    except Exception as e: return p.stem,'ОШИБКА '+repr(e)[:80],0,0,0,0,0,0,0,0
if __name__=='__main__':
    t=np.random.default_rng(1).normal(128,20,(64,64,4)); y=np.linspace(0,200,64)[:,None,None]*np.ones((64,64,4)); assert max(seam(t))<1.3 and seam(y)[0]>30>2>seam(y)[1],(seam(t),seam(y))
    with ProcessPoolExecutor(5) as e: R=list(e.map(one,sorted(IN.glob('*.tex')),chunksize=8))
    open(D/'report.tsv','w').write('ключ\tимя\tш\tв\tшовВ\tшовГ\tHDв\tHDг\tуровеньЦвет\tуровеньПестр\n'+'\n'.join('\t'.join(str(round(q,2)) if isinstance(q,float) else str(q) for q in r) for r in R))
    bad=[r for r in R if any(o<1.3 and s>1.5*o and s>1.4 for s,o in zip(r[4:6],r[6:8]))]; print(len(R),'карт, ошибок чтения',sum('ОШИБКА' in str(r[1]) for r in R),'| швы, которых нет в игре:',len(bad)); [print('шов',*(round(q,2) if isinstance(q,float) else q for q in r)) for r in sorted(bad,key=lambda r:-max(r[4:6]))[:45]]
    m=sorted(R,key=lambda r:-r[8]); print('скачок цвета уровней:'); [print(*(round(q,2) if isinstance(q,float) else q for q in r)) for r in m[:8]]; m=sorted(R,key=lambda r:-r[9]); print('скачок пестроты:'); [print(*(round(q,2) if isinstance(q,float) else q for q in r)) for r in m[:10]]

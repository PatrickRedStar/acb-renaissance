"""steep.py — крутизна рельефа у каждой карты высот стен: наклон = глубина * перепад на точку. Выше ~1,5 сдвиг картинки вырождается в столбики («щётки» на камнях и черепице 27.12)."""
import re,os,sys,numpy as np
os.nice(19); G=1.8; CAP=.07; HD='gfx/hd'
def entries():      # ключ, глубина, ширина картинки к высоте
    for k,a,s in re.findall(r'\{\s*0x([0-9a-f]+)\s*,\s*(\d+)(?:\s*,\s*(-?\d+)[^}]*)?\s*\}',open('gfx/wall_keys.h').read()): yield int(k,16),int(a),2.**int(s or 0)
def keys(): return [(k,a) for k,a,_ in entries()]
def hmap(k,d=HD):
    b=open(f'{d}/w_{k:08x}.tex','rb').read(); assert b[:4]==b'HD01' and b[12:16]==b'\x32\0\0\0',f'{k:08x}: не карта высот'; w,h=np.frombuffer(b,'<u4',2,4); return np.frombuffer(b,np.uint8,int(w)*int(h),20).reshape(h,w).astype(np.float32)/255
def steep(m,d,asp=1):      # перепады на 2 точки: столько видно вплотную; asp — ширина картинки к высоте
    x=np.abs(np.roll(m,-2,1)-m)*m.shape[1]/2*d; y=np.abs(np.roll(m,-2,0)-m)*m.shape[0]/2*d*asp; s=np.hypot(x,y); return np.percentile(s,[50,90,97]),(s>1.5).mean()
def one(t):
    k,a,asp=t
    try: m=hmap(k,sys.argv[1] if len(sys.argv)>1 else HD)
    except FileNotFoundError: return None
    d=min(a*1e-4*G,CAP); p,f=steep(m,d,asp); return p[1],k,a,d,p,f
if __name__=='__main__':
    from multiprocessing import Pool
    with Pool(8) as P: R=[r for r in P.map(one,list(entries()),8) if r]
    R.sort(reverse=True); A=np.array([r[0] for r in R]); print('карт',len(R),'наклон p90: медиана %.2f, выше 1.5 у %d, выше 3 у %d'%(np.median(A),(A>1.55).sum(),(A>3).sum()))
    for r in R[:14]: print('%08x глубина %.4f наклон p50 %.2f p90 %.2f p97 %.2f, круче 1.5: %d%%'%(r[1],r[3],*r[4],r[5]*100))

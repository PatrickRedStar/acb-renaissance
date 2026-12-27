"""Мигание с поправкой на движение камеры: блок 32x32 ищется в прошлом кадре (сдвиг до ±12), и если лучшее совпадение всё равно плохое, а через кадр блок вернулся — это мигание. flick2.py файл[:с:по] ... -> S/flick2.jpg"""
import sys,subprocess,numpy as np
from multiprocessing import Pool
from PIL import Image
S='/tmp/acb-graphics-lab/'; W,H,B=640,352,16
def rd(f,a,b):
    r=subprocess.run(['ffmpeg','-v','error','-ss',str(a),'-t',str(b-a),'-i',f,'-vf',f'scale={W}:360:flags=area,crop={W}:{H}:0:0,format=gray','-f','rawvideo','-'],stdout=subprocess.PIPE).stdout; return np.frombuffer(r,np.uint8).reshape(-1,H,W).astype(np.float32)
def coarse(a,b):      # общий сдвиг кадра
    A,Bf=np.fft.rfft2(a-a.mean()),np.fft.rfft2(b-b.mean()); r=np.fft.irfft2(A*np.conj(Bf)/(np.abs(A*Bf)+1e3)); i=int(r.argmax()); y,x=divmod(i,r.shape[1]); h,w=r.shape; return (y-h if y>h//2 else y),(x-w if x>w//2 else x)
def res(a,b,g):       # остаток блоков a после лучшего сдвига b
    best=np.full((H//B,W//B),1e9,np.float32)
    for dy in range(-2,3):
        for dx in range(-2,3):
            q=np.roll(b,(g[0]+dy,g[1]+dx),(0,1)); e=np.abs(a-q).reshape(H//B,B,W//B,B).mean((1,3)); best=np.minimum(best,e)
    return best
def one(t):
    f,a,b=t; V=rd(f,a,b); out=[]
    for i in range(1,len(V)-1):
        p,c,n=V[i-1],V[i],V[i+1]
        if np.abs(c-p).mean()>25: continue
        r1=res(c,p,coarse(c,p)); r2=res(n,c,coarse(n,c)); r3=res(n,p,coarse(n,p)); e=np.minimum(r1,r2)-1.15*r3; e[:6,:5]=0; e[:, -1]=0; out.append((a+i/20,e))
    return f,out
if __name__=='__main__':
    T=[]
    for x in sys.argv[1:]:
        p=x.split(':'); s,e=(float(p[1]),float(p[2])) if len(p)==3 else (0,60)
        k=s
        while k<e: T.append((p[0],k,min(k+5,e))); k+=5
    with Pool(7) as P: R=P.map(one,T,1)
    acc={}
    for f,O in R:
        for t,e in O: acc.setdefault((f,int(t)),[]).append(np.clip(e-1.5,0,20))
    A=sorted(((float(np.sort(np.sum(v,0).ravel())[-12:].sum()),f,s,np.sum(v,0)) for (f,s),v in acc.items()),key=lambda t:-t[0]); [print(f.split('/')[-1],f'{s} с, сила {n:.0f}') for n,f,s,_ in A[:14]]
    o=Image.new('RGB',(1920,1590))
    for k,(n,f,s,m) in enumerate(A[:6]):
        q=S+'fk.png'; subprocess.run(['ffmpeg','-v','error','-ss',str(s+.5),'-i',f,'-frames:v','1','-vf','scale=960:-1','-y',q]); im=np.asarray(Image.open(q).convert('RGB')).copy(); mm=np.zeros((540,960),np.float32); z=np.repeat(np.repeat(m,24,0),24,1); mm[:528,:960]=z[:528,:960]; hot=mm>max(4,np.sort(m.ravel())[-14]); ed=hot&~(np.roll(hot,2,0)&np.roll(hot,-2,0)&np.roll(hot,2,1)&np.roll(hot,-2,1)); im[ed]=(255,0,255); o.paste(Image.fromarray(im).resize((960,530)),(k%2*960,k//2*530))
    o.save(S+'flick2.jpg',quality=88)

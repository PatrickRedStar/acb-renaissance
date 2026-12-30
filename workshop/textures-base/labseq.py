"""Сравнение вариантов lab.txt за один проход живой игры: камера качается, варианты меняются по кругу. labseq.py "x0 y0 x1 y1" ПОВТОРОВ имя=числа имя=числа ... -> мигание участка по вариантам (среднее и разброс по повторам), S/seq.jpg — кадры"""
import sys,os,subprocess,time,threading,glob,numpy as np
from multiprocessing import Pool
from PIL import Image
S='/tmp/acb-lab/'; G=(os.environ.get('ACB_GAME') or os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))+'/lab.txt'; W,H,B,st=2560,1440,64,32; AMP=float(os.environ.get('AMP','.36')); HALF=.75; P=2*HALF+.2
os.environ.update(DISPLAY=':0',XAUTHORITY=glob.glob('/run/user/1000/.mutter-Xwaylandauth*')[0],LC_ALL='C')
win=np.outer(np.hanning(B),np.hanning(B)).astype(np.float32); fy=np.fft.fftfreq(B)[:,None].astype(np.float32); fx=np.fft.rfftfreq(B)[None].astype(np.float32); co=slice(16,48)
def match(c,p):
    A=np.fft.rfft2((c-c.mean((1,2),keepdims=True))*win); Q=np.fft.rfft2((p-p.mean((1,2),keepdims=True))*win); X=A*np.conj(Q); r=np.fft.irfft2(X/(np.abs(X)+.02*np.abs(X).max((1,2),keepdims=True)+1e-6),(B,B)); i=r.reshape(len(r),-1).argmax(1); y,x=i//B,i%B; k=np.arange(len(r)); q=lambda m,c,p:np.clip(.5*(m-p)/(m-2*c+p-1e-9),-.5,.5)
    dy=np.where(y>B//2,y-B,y)+q(r[k,y-1,x],r[k,y,x],r[k,(y+1)%B,x]); dx=np.where(x>B//2,x-B,x)+q(r[k,y,x-1],r[k,y,x],r[k,y,(x+1)%B]); m=np.fft.irfft2(np.fft.rfft2(p)*np.exp(-2j*np.pi*(fy*dy[:,None,None]+fx*dx[:,None,None])),(B,B)); return np.abs(c-m)[:,co,co].mean((1,2)),np.hypot(dx,dy)
def seg(a):
    v,t0,n,box=a; x0,y0,x1,y1=box; w,h=x1-x0,y1-y0; big=w*h>5e5; s_=72 if big else st; r=subprocess.run(['ffmpeg','-v','error','-ss','%.3f'%t0,'-i',v,'-frames:v',str(n),'-vf',f'crop={w}:{h}:{x0}:{y0},format=gray','-f','rawvideo','-'],stdout=subprocess.PIPE).stdout; F=np.frombuffer(r,np.uint8).reshape(-1,h,w).astype(np.float32); T=lambda f:np.lib.stride_tricks.sliding_window_view(f,(B,B))[::s_,::s_].reshape(-1,B,B); e=[];d=[]
    for i in range(1,len(F)-1,5 if big else 2):
        c=T(F[i]); a_,s1=match(c,T(F[i-1])); b_,s2=match(c,T(F[i+1])); ok=(s1<28)&(s2<28)&((s1>.4)|(s2>.4)); q=np.abs(np.diff(c[:,co,co],axis=2)).mean((1,2)); ok&=q>2.5
        if ok.sum()>4: e.append(np.minimum(a_,b_)[ok].mean()); d.append(q[ok].mean())
    return (np.mean(e),np.mean(d),len(e)) if e else (np.nan,np.nan,0)
def run(box,rep,V,name='seq'):
    N=len(V)*rep; vid=S+name+'.mkv'; w=subprocess.run("for w in $(xprop -root _NET_CLIENT_LIST | grep -oE '0x[0-9a-f]+'); do xprop -id $w WM_NAME | grep -q Assassin && echo $w; done | tail -1",shell=True,capture_output=True,text=True).stdout.strip(); ff=subprocess.Popen(['ffmpeg','-hide_banner','-nostats','-loglevel','error','-y','-f','x11grab','-draw_mouse','0','-framerate','60','-window_id',w,'-video_size','2560x1440','-i',':0','-t','%.2f'%(N*P+1.2),'-c:v','h264_nvenc','-preset','p1','-rc','constqp','-qp','16','-g','15',vid]); time.sleep(.9); act=[]
    for i in range(N): act+=[f'cam:{AMP}:0:{HALF}','wait:.1',f'cam:-{AMP}:0:{HALF}','wait:.1']
    t0=time.time(); pad=subprocess.Popen(['python3','gfx/pad.py']+act,stdout=subprocess.DEVNULL); T=[]
    for i in range(N):
        while time.time()<t0+i*P: time.sleep(.004)
        open(G,'w').write(V[i%len(V)][1]); T.append(i*P)
    ff.wait(); pad.wait(); open(G,'w').write('0'); J=[(vid,.55+t+.45,int(60*(P-.5)),box) for t in T]
    with Pool(8) as p: R=p.map(seg,J)
    print('%-12s %8s %8s %8s'%('вариант','мигание','деталь','доля'))
    for k,(n,_) in enumerate(V):
        q=np.array([R[i][:2] for i in range(k,N,len(V))]); z=q[:,0]/q[:,1]; print('%-12s %8.2f %8.2f %8.3f ±%.3f'%(n,np.nanmean(q[:,0]),np.nanmean(q[:,1]),np.nanmean(z),np.nanstd(z)))
    o=Image.new('RGB',((box[2]-box[0]),(box[3]-box[1])*len(V)))
    for k in range(len(V)): subprocess.run(['ffmpeg','-v','error','-ss','%.2f'%(T[k+len(V)*(rep-1)]+.55+.9),'-i',vid,'-frames:v','1','-y',S+'x.png']); o.paste(Image.open(S+'x.png').convert('RGB').crop(box),(0,(box[3]-box[1])*k))
    o.save(S+name+'.jpg',quality=92)
def num(t):   # "18:1,20:1.5" -> строка для lab.txt
    if ':' not in t: return t
    q=dict(x.split(':') for x in t.split(',')); return ' '.join(q.get(str(i),'0') for i in range(1,48))
if __name__=='__main__': run(tuple(map(int,sys.argv[1].split())),int(sys.argv[2]),[(x.split('=',1)[0],num(x.split('=',1)[1])) for x in sys.argv[3:]])

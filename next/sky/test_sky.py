"""The real constants of sky.h and the shipped programs, frame by frame over a piece of the sky at noon with the clouds drifting:
no hatching where a turn has just uncovered the sky nor later on the standing camera, and the puffs as sharp as before.
The truth is the same ray averaged over 16 starts, what an endless history of a frozen sky would give."""
from pathlib import Path
import ctypes, re, runpy, shutil, subprocess, sys, tempfile
HERE=Path(__file__).resolve().parent; ROOT=HERE.parents[1]; sys.path[:0]=[str(ROOT/'tools'),str(HERE.parent/'grade')]
import numpy as np
from baseline import overlay
from ps3 import count, run
F=np.float32; W,H,SW,SH=1920,1080,2560,1440; TAN=(.7585,.4267); LUMA=np.array([.3,.59,.11],F); END=(0,28)
FAKE='''#include <math.h>
#include <string.h>
typedef unsigned char BYTE; typedef unsigned UINT; static float ab(float x) { return fabsf(x); } static float sq(float x) { return sqrtf(x); }
static int frameNo, part; static float skM[2][3][4], M[3][4]; static UINT skW[2] = { 1920 }, skH[2] = { 1080 };
'''


class Code:
    """The frame constants, cut out of sky.h, and both programs of a build copy."""
    def __init__(s,g,out):
        t=(g/'sky.h').read_text(); cut=lambda a,b:t[t.index(a):t.index(b,t.index(a))]+'\n'
        new='sky_state.h' in t; body=FAKE+cut('#ifndef SKKQ','enum {')+cut('static void skX(','static HRESULT skVol(').replace('#include "sky_state.h"','')
        if new: body+=(g/'sky_state.h').read_text()
        body+='void keep(int no, int p, float (*k)[4]) { int q = 0; frameNo = no; part = p; '+cut('for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) skM[q][i][j]',' } }\n')+'}\n'
        body+='void quarter(int no, float (*k)[4], float *o) { int q = 0, cont = 1; frameNo = no; '+cut('if (cont) { float (*O)[4]','k[14][0] = cont')+cut('static const BYTE X4[4]','ok = skPut(d, r[sQs]')+'memcpy(o, g, sizeof g); }\n'
        (out/'sky.c').write_text(body); subprocess.run(['clang','-std=gnu11','-O1','-w','-shared','-fPIC',out/'sky.c','-lm','-o',out/'sky.so'],check=True); s.c=ctypes.CDLL(str(out/'sky.so'))
        a=(g/'ao_sh.h').read_text(); s.sky,s.mix=(tuple(int(x,16) for x in re.search(r'DWORD '+n+r'\[\] = \{([^}]*)\}',a)[1].split(',')) for n in ('SkPs','SkMx'))


def volume(q):
    n=VOL.shape[0]; p=q[...,:3]*n-.5; i=np.floor(p); x,y,z=np.moveaxis((p-i).astype(F),-1,0)[...,None]; i,j,k=np.moveaxis(i.astype(int)%n,-1,0); I,J,K=(i+1)%n,(j+1)%n,(k+1)%n
    v=0
    for a,b in ((k,1-z),(K,z)): v=v+((VOL[a,j,i]*(1-x)+VOL[a,j,I]*x)*(1-y)+(VOL[a,J,i]*(1-x)+VOL[a,J,I]*x)*y)*b
    return v[...,[0,0,0,1]]


def linear(t,x0,y0,w,h):      # t: a piece of a w*h texture from x0,y0. Two pixels past its rim repeat, the rest is empty
    t=np.pad(np.pad(t,((2,2),(2,2),(0,0)),'edge'),((1,1),(1,1),(0,0))); n,m=t.shape[:2]
    def f(u):
        a,b=u[...,0]*w-x0+2.5,u[...,1]*h-y0+2.5; a,b=np.round(a*256)/256,np.round(b*256)/256; i,j=np.floor(a),np.floor(b); r,s=(a-i)[...,None],(b-j)[...,None]      # 8 bits between texels
        p=lambda q,k:t[np.clip(q,0,n-1).astype(int),np.clip(k,0,m-1).astype(int)]
        return ((p(j,i)*(1-r)+p(j,i+1)*r)*(1-s)+(p(j+1,i)*(1-r)+p(j+1,i+1)*r)*s).astype(F)
    return f


def grid(x,y,w,h,W,H): u,v=np.meshgrid((x+np.arange(w)+.5)/W,(y+np.arange(h)+.5)/H); return np.stack([u,v,0*u,0*u+1],-1).astype(F)
def nothing(q): return np.zeros(q.shape,F)
def half(t): return np.nan_to_num(t).astype(np.float16).astype(F)


def frame(yaw,pitch,t):      # c4 on: camera, sun at noon, colours of sky.h by day, wind
    k=np.zeros((16,4),F); y,p=np.radians([yaw,pitch]); f=np.array([np.cos(p)*np.sin(y),np.cos(p)*np.cos(y),np.sin(p)]); r=np.array([np.cos(y),-np.sin(y),0]); k[:3,:3]=f,TAN[0]*r,TAN[1]*np.cross(r,f)
    e,a=np.radians([48,35]); k[3]=np.cos(e)*np.sin(a),np.cos(e)*np.cos(a),np.sin(e),.355
    k[4:10]=[[.235,.41,.62,0],[.72,.8,.875,0],[1,.93,.8,1],[.73,.79,.87,0],[.42,.455,.51,0],[1,.93,.8,0]]; k[10]=40+t*.012,17+t*.005,W,H; return k


def ptr(a): return ctypes.c_void_p(a.ctypes.data)
def regs(k): return {4+i:tuple(v) for i,v in enumerate(k)}


def play(code,x,y,w,h,frames):
    """The standing camera after a turn that left no history, 60 frames a second."""
    old=np.zeros((h,w,4),F); code.c.keep(100,0,ptr(frame(*END,0)))
    for n in range(1,frames+1):
        k=frame(*END,n/60); g=np.zeros((15,4),F); code.c.quarter(n+100,ptr(k),ptr(g)); q=half(run(code.sky,grid(x//2,y//2,w//2,h//2,W/2,H/2),regs(g),{0:volume,1:nothing}))
        old=half(run(code.mix,grid(x,y,w,h,W,H),regs(k),{0:linear(q,x//2,y//2,W/2,H/2),1:linear(old,x,y,W,H)})); code.c.keep(n+100,1,ptr(k)); yield old


def truth(code,x,y,w,h,v,t,starts=16):
    k=frame(*v,t); k[10,2:]=0; k[14,0]=1; out=[]
    for i in range(starts): k[0,3]=(i+.5)/starts; out.append(run(code.sky,grid(x,y,w,h,W,H),regs(k),{0:volume,1:nothing}))
    return np.array(out)


def show(t,x,y):      # skyup.hlsl: the four samples of a screen pixel, half a target pixel to each side
    h,w=t.shape[:2]; f=linear(t,x,y,W,H); u=grid(int(np.ceil(x*4/3))+2,int(np.ceil(y*4/3))+2,w*4//3-5,h*4//3-5,SW,SH)
    return sum(f(u+np.array([a*2/3/SW,b*2/3/SH,0,0],F)) for a in (-1,1) for b in (-1,1))[...,:3]/4


def judge(img,ref,edge):
    """In 1/255 of brightness on the edges: rms error, and stripes of 2.8 to 6 pixels that do not follow the true picture. Then the share of true detail of 8 to 16 and 4 to 8 pixels that is left."""
    d,r,edge=((a@LUMA if a.ndim==3 else a)[14:-14,14:-14] for a in (img,ref,edge)); win=np.hanning(d.shape[0])[:,None]*np.hanning(d.shape[1]); a,b=np.fft.fft2(d*win),np.fft.fft2(r*win)
    p=1/np.maximum(np.hypot(np.fft.fftfreq(d.shape[0])[:,None],np.fft.fftfreq(d.shape[1])),1e-9)
    def part(lo,hi): m=(p>=lo)&(p<hi); return a[m],b[m],(a[m]*b[m].conj()).sum(),(abs(b[m])**2).sum()
    u,_,c,n=part(2.8,6); stripes=255*np.sqrt(max((abs(u)**2).sum()-abs(c)**2/n,0))/d.size/np.sqrt((win**2).mean()*edge.mean())
    return 255*np.sqrt(((d-r)[edge]**2).mean()),stripes,*(q[2].real/q[3] for q in (part(8,16),part(4,8)))


def builds(tmp):
    old=tmp/'old'; shutil.copytree(ROOT/'upstream/gfx',old)
    for v in ('y8','y9'): overlay(old,ROOT/'upstream'/v)
    new=tmp/'new'; shutil.copytree(old,new); runpy.run_path(str(HERE/'apply.py'))['apply'](new); return Code(old,old),Code(new,new)


if __name__=='__main__':
    X,Y,w,h=800,410,128,96
    with tempfile.TemporaryDirectory(prefix='sky-') as t:
        t=Path(t); subprocess.run([sys.executable,'-B',ROOT/'upstream/ai_textures/cloudvol.py',t/'cloud.bin'],check=True,stdout=subprocess.DEVNULL); VOL=np.fromfile(t/'cloud.bin',np.uint8,offset=8).reshape(96,96,96,2).astype(F)/255
        old,new=builds(t); (a,ta),(b,tb)=count(old.mix),count(new.mix); print('history pass %d>%d instructions, reads %d>%d'%(a,b,ta,tb)); assert tb<=7 and b-a<=110 and old.sky==new.sky
        shots=[{n:q for n,q in enumerate(play(c,X,Y,w,h,40),1) if n in (8,40)} for c in (old,new)]
        def share(no,yaw): k=frame(yaw,28,1); g=np.zeros((15,4),F); new.c.quarter(no,ptr(k),ptr(g)); return k[14,:2]      # the new, and how far two rows are averaged
        for no,yaw,want in ((140,0,(.1,0)),(141,.002,(.1,0)),(142,.02,(.34,1)),(146,0,(.34,.75)),(162,0,(1/6,0))): assert np.allclose(share(no,yaw),want,atol=1e-4),'history after a turn of .04 and .4 pixels'
        for n in (8,40):
            rays=truth(new,X,Y,w,h,END,n/60); ref=show(rays.mean(0),X,Y); edge=np.std([show(q,X,Y)@LUMA for q in rays[::2]],0)>4/255; a,b=(judge(show(s[n],X,Y),ref,edge) for s in shots)
            print('%d frames after a turn'%n,*('rms %.2f, stripes %.2f, detail %.2f %.2f'%q for q in (a,b)),sep=' | ')
            assert a[1]>1.1,'the old code passes, so this proves nothing'; assert b[1]<.6 and b[0]<.85*a[0],'hatching'
            assert n==8 or b[0]<.5*a[0] and b[2]>.93 and b[3]>.7,'lost shape'      # right after a turn the finest detail is still softer
            assert shots[1][n][rays[0,...,3]>=1][:,3].min()>.99,'the sky of the game shows through'

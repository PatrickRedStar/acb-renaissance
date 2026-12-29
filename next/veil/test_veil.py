"""The real discard of fade.h, TaN of taa.hlsl and the detail pass ClPs of the grade layer, frame by frame, on numpy.
Dissolved leaves must show no pattern, standing or turning, at the same share of leaf as before; bars, ropes and a still
picture must stay as the plain averaging TaP leaves them. The old code must fail."""
from pathlib import Path
import ctypes, re, runpy, shutil, struct, subprocess, sys, tempfile
HERE=Path(__file__).resolve().parent; ROOT=HERE.parents[1]; sys.path[:0]=[str(ROOT/'tools'),str(HERE.parent/'grade')]
import numpy as np
from baseline import overlay
from ps3 import count, run
F=np.float32; N=96; X0,Y0=1301,502; P=(1.00002,-.1); TX,TY=.7585*N/2560,.4267*N/1440; LUM=np.array([.3,.59,.11])
SM=((-.125,-.375),(.375,-.125),(-.375,.125),(.125,.375))      # the D3D samples, 0 is the one RESZ copies
LEAF,SKY,FAR=np.array((.13,.17,.08)),np.array((.82,.84,.87)),9000
FAKE='''#include <math.h>
#include <string.h>
#define FADETEST
#define WINAPI
#define Log(...)
typedef unsigned DWORD, UINT; typedef int HRESULT; typedef void Dev, IDirect3DPixelShader9;
static int frameNo; static const DWORD *src; static DWORD *dst; static UINT words, len; static float sq(float x) { return sqrtf(x); }
static HRESULT IDirect3DPixelShader9_GetFunction(void *p, void *a, UINT *n) { *n = words*4; memcpy(a, src, words*4); return 0; }
static HRESULT make(const DWORD *o, void *r) { static int made; for (len = 1; o[len] != 0xFFFF;) len += 1 + ((o[len] & 0xFFFF) == 0xFFFE ? o[len] >> 16 & 0x7FFF : o[len] >> 24 & 15); len++; memcpy(dst, o, len*4); *(void **)r = &made; return 0; }
#define IDirect3DDevice9_CreatePixelShader(d, o, r) make(o, r)
'''


def reg(k,n,m=0xe4,extra=0): return 0x80000000|(k&7)<<28|(k&0x18)<<8|n|m<<16|extra
# what fadePS looks for in a shader of the game: a texture, and eye minus world point, c12 - v1
GAME=[0xffff0300,0x0200001f,0x80010005,0x900f0001,0x0200001f,0x90000000,0xa00f0800,0x03000002,0x80070000,reg(2,12),reg(1,1,extra=0x1000000),0x02000001,0x800f0800,reg(0,0),0xffff]


class Build:
    """The programs of a build copy, and the constants of fadeDraw for a frame."""
    def __init__(s,g,out):
        t,a=(g/'fade.h').read_text(),(g/'taa.h').read_text(); cut=lambda t,a,b:t[t.index(a):t.index(b,t.index(a))]
        c=FAKE+(cut(a,'static float fdShift(','\n')+'\n' if 'fdShift' in a else '')+t+'''
void patch(const DWORD *a, UINT n, DWORD *o, UINT *m) { src = a; words = n; dst = o; fadePS(0, (void *)a); *m = len; }
void consts(int f, const float *eye, const float *hero, int on, float *c) { frameNo = f; memcpy(fdE, eye, 12); memcpy(hrP, hero, 12); hrF = on ? f : -99; fadeCone(f); '''+cut(t,'c[0] = 1/(FDF','\n    }')+'}\n'
        (out/'fade.c').write_text(c); subprocess.run(['clang','-std=gnu11','-O1','-w','-shared','-fPIC',out/'fade.c','-lm','-o',out/'fade.so'],check=True); s.c=ctypes.CDLL(str(out/'fade.so'))
        o,n,w=np.zeros(4200,np.uint32),ctypes.c_uint(),np.array(GAME,np.uint32); s.c.patch(ptr(w),len(w),ptr(o),ctypes.byref(n)); o=[int(x) for x in o[:n.value]]; s.extra=len(o)-len(w); s.cost=count(o)[0]-count(GAME)[0]
        i=o.index(0x01000041); s.keep=tuple(o[:i])+(0x02000001,0x800f0800,reg(0,o[i+1]&0x7ff),0xffff)      # what texkill tests goes to the output
        h=(g/'ao_sh.h').read_text(); s.tan,s.tap=(tuple(int(x,16) for x in re.search(r'DWORD '+q+r'\[\] = \{([^}]*)\}',h)[1].split(',')) for q in ('TaN','TaP')); s.new='fdShift' in a

    def const(s,f,eye=(0,0,0),hero=(0,0,3.5),on=0):
        c,e,h=np.zeros(12,F),np.array(eye,F),np.array(hero,F); s.c.consts(f,ptr(e),ptr(h),on,ptr(c)); return c

    def kept(s,f,i,point,on=0):      # sample i of every pixel: does the leaf at this point of the world stay
        c=s.const(f,on=on); v=np.zeros((N,N,4),F); v[...,0]=XX+X0+SM[i][0]; v[...,1]=YY+Y0+SM[i][1]; k={206+q:tuple(c[4*q:4*q+4]) for q in range(3)}; k[12]=(0,0,0,1)
        return (run(s.keep,np.concatenate([point,np.ones((N,N,1))],-1).astype(F),k,{},vpos=v)>=0).all(-1)


def ptr(a): return ctypes.c_void_p(a.ctypes.data)
YY,XX=np.mgrid[:N,:N].astype(float); U,V=np.meshgrid((np.arange(N)+.5)/N,(np.arange(N)+.5)/N); UV=np.stack([U,V,0*U,0*U+1],-1).astype(F)
def point(t): return lambda u:t[np.clip(np.floor(u[...,1]*N),0,N-1).astype(int),np.clip(np.floor(u[...,0]*N),0,N-1).astype(int)]
def linear(t):
    def f(u):
        a,b=(np.round((u[...,q]*N-.5)*256)/256 for q in (0,1)); i,j=np.floor(a),np.floor(b); r,s=(a-i)[...,None],(b-j)[...,None]; p=lambda q,k:t[np.clip(q,0,N-1).astype(int),np.clip(k,0,N-1).astype(int)]
        return ((p(j,i)*(1-r)+p(j,i+1)*r)*(1-s)+(p(j+1,i)*(1-r)+p(j+1,i+1)*r)*s).astype(F)
    return f
def rgba(c): return np.concatenate([c,c[...,:1]],-1).astype(F)
def byte(c): return np.round(np.clip(c,0,1)*255)/255
def ripple(a):
    a=a@LUM; k=np.lib.stride_tricks.sliding_window_view(a,(5,5)).mean((-1,-2)); return 255*np.sqrt(((a[2:-2,2:-2]-k)[8:-8,8:-8]**2).mean())


def taa(b,code,frames,yaw=0,start=100):
    """frames(n) -> colour and distance of frame n; the camera turns by yaw pixels a frame."""
    H=np.zeros((N,N,4),F); t=yaw*TX*2/N; c,s=np.cos(t),np.sin(t); M=np.array([[c,0,s],[0,1,0],[-s,0,c]])*np.array([TX,TY,1])/np.array([TX,TY,1])[:,None]; out=[]      # the view of this frame in the last one
    for n,(col,z) in enumerate(frames):
        f=start+n; k={0:(*P,0,0),1:(TX,TY,1/N,1/N),7:(.76,1.1,.035,float(n>0)),**{4+i:(*M[i],0) for i in range(3)}}; k[8]=(fr(b.const(f)[2]+X0*5/9+Y0/3),0,0,0) if b.new else (0,0,1,0); k[9]=(0,1.65,0,0)
        H=run(code,UV,k,{0:point(rgba(col)),1:point((P[0]+P[1]/z)[...,None].astype(F)),2:linear(H)}).astype(np.float16).astype(F); out.append((byte(H[...,:3]),col,z))
    return out


def fr(x): return x-np.floor(x)
def detail(c,z,raw):      # ClPs over the finished frame; its surroundings are the mean of the frame at the distance of the pixel
    q=np.zeros((N,N,4),F); q[...,:3]=raw.mean((0,1))**2; q[...,3]=z.min()
    o=run(CLAR,UV,{0:(*P,0,0),1:(TX,TY,1/N,1/N),4:(.245,.12,.05,1),5:(.65,0,0,0)},{0:linear(rgba(c)),1:point((P[0]+P[1]/z)[...,None].astype(F)),2:linear(q),3:lambda u:np.ones(u.shape,F)})[...,:3]; return byte(np.where(z[...,None]>2000,c,o))
def leaves(b,share,yaw,n=20):      # a leaf filling the view at the distance where this share of it is left
    d=.65+share
    for f in range(n):
        col=0
        for i,(x,y) in enumerate(SM):
            v=np.stack([((XX+x+.5)/N*2-1)*TX,(1-(YY+y+.5)/N*2)*TY,0*XX+1],-1); k=b.kept(100+f,i,v/np.linalg.norm(v,axis=-1,keepdims=True)*d); col=col+np.where(k[...,None],LEAF,SKY)/4
            if not i: z=np.where(k,d,FAR)
        yield byte(col),z


def bars(kind,sx,n=20):      # real things a metre away, moving across the screen
    for f in range(n):
        col=0
        for i,(x,y) in enumerate(SM):
            a,c=XX+x-sx*f,YY+y; k={'bar':fr(a/22)*22<1,'rail':fr(c/22)*22<2,'rope':fr((a*.8+c*.6)/40)*40<2.2,'grid':(fr((a+c)*.7071/14)*14<1.5)|(fr((a-c)*.7071/14)*14<1.5)}[kind]; col=col+np.where(k[...,None],.09,SKY)/4
            if not i: z=np.where(k,1.3,FAR)
        yield byte(col),z


if __name__=='__main__':
    with tempfile.TemporaryDirectory(prefix='veil-') as t:
        t=Path(t); g=t/'old'; shutil.copytree(ROOT/'upstream/gfx',g)
        for v in ('y8','y9'): overlay(g,ROOT/'upstream'/v)
        shutil.copytree(g,t/'new'); runpy.run_path(str(HERE/'apply.py'))['apply'](t/'new'); old,new=Build(g,g),Build(t/'new',t/'new')
        grade=runpy.run_path(str(HERE.parent/'grade/apply.py')); CLAR=grade['compile_ps']((g/'ao/common.hlsl').read_text()+grade['swap']((g/'ao/clar.hlsl').read_text(),grade['SHADERS']['ClPs'][1]+[(' if (z > 2000) return c;','')]))      # the interpreter has no early return, detail() does it
        print('leaf shader +%d>+%d instructions, averaging %d>%d, reads %d>%d'%(old.cost,new.cost,count(old.tan)[0],count(new.tan)[0],count(old.tan)[1],count(new.tan)[1])); assert new.extra<=140 and new.cost<=old.cost+4 and count(new.tan)[1]<=21 and new.tap==old.tap
        at=lambda d:np.broadcast_to(np.array([0,0,d],F),(N,N,3)); worst=0
        for f in range(64):      # the pattern itself: sample 0 is never dithered, any 3x3 pixels hold the same share, and the mean is the old one
            d=.65+(f*.37+.013)%1; m=[new.kept(f,i,at(d)) for i in range(4)]; s=np.lib.stride_tricks.sliding_window_view(sum(q*1 for q in m),(3,3)).sum((-1,-2)); assert m[0].all()==(d>=1.15) and m[0].any()==m[0].all(),'pattern in the depth'; assert np.ptp(s)==0,'uneven pattern'; worst=max(worst,abs(s[0,0]/36-(d-.65)))
        assert worst<=1/36+1e-4; o=old.kept(3,0,at(.95)); assert o.any() and not o.all(),'the old code passes, so this proves nothing'
        for b in (old,new): assert abs(np.mean([[b.kept(f,i,at(2.),1).mean() for i in range(4)] for f in range(64)])-.22)<.01 and all(b.kept(5,i,at(d)).all()==(d>1) and b.kept(5,i,at(d)).any()==(d>1) for i in range(4) for d in (.6,1.7)),'share of leaf'      # before the hero, at the eye, past the edge
        for share in (.22,.62):
            for yaw in (0,2.2):
                r=[]
                for b in (old,new): q=taa(b,b.tan,leaves(b,share,yaw),yaw)[-4:]; r+=[np.mean([ripple(c) for c,_,_ in q]),np.mean([ripple(detail(*x[::2],x[1])) for x in q]),255*np.mean([(c@LUM).mean() for c,_,_ in q])]
                print('leaf share %.2f, turn %.1f px: ripple %.1f, after the detail pass %.1f > %.1f, %.1f, brightness %+.1f'%(share,yaw,*r[:2],*r[3:5],r[5]-r[2])); assert r[4]<(1.5 if yaw else .3) and abs(r[5]-r[2])<4,'pattern'
                assert share>.5 or r[1]>8,'the old code passes, so this proves nothing'
        for kind in ('bar','rail','rope','grid'):
            for sx in (0,.5,3):
                a,b=(taa(new,c,bars(kind,sx)) for c in (new.tap,new.tan)); d=[255*np.sqrt((((x[0]-y[0])@LUM)**2).mean()) for x,y in zip(a[-4:],b[-4:])]; assert max(d)<.8,('thin things',kind,sx,max(d))
        rng=np.random.default_rng(3); im=byte(.45+.12*rng.normal(size=(N,N,1))+.05*rng.normal(size=(N,N,3))); z=np.full((N,N),20.); H=[(im,z)]*16; d=max(255*np.sqrt((((x[0]-y[0])@LUM)**2).mean()) for x,y in zip(taa(new,new.tap,H)[-4:],taa(new,new.tan,H)[-4:])); assert d<.3,('a still picture',d)      # noise, the worst there is; frames of the game stay under .05
        print('Veil OK: bars, ropes and a still picture as without leaves')

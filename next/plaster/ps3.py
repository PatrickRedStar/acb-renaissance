"""Run the wall program made by the real C generator on the CPU.

build(gfx) compiles wallPS, sunCut and plaster.h from a prepared gfx folder.
run() interprets ps_3_0 bytecode over an image, two by two pixel derivatives included."""
import struct, subprocess as sp
from pathlib import Path
import numpy as np

DRIVER=r"""
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned DWORD,UINT;
typedef unsigned char BYTE;
typedef int HRESULT,Dev,IDirect3DPixelShader9;
#include "sun_ps.h"
static DWORD raw[8192],middle[12288],final[16384];
static UINT words,used;
static float sq(float x){return __builtin_sqrtf(x);}
static float ab(float x){return __builtin_fabsf(x);}
#define IDirect3DPixelShader9_GetFunction(p,a,z) (memcpy((a),raw,words*4),*(z)=words*4,0)
#define IDirect3DDevice9_CreatePixelShader(d,code,dst) (assert(m<=12288), memcpy(middle,(code),m*4),used=m,*(dst)=ps,0)
#define Log(...) ((void)0)
"""
MAIN=r"""
static void put(const void *p,UINT n){assert(fwrite(&n,4,1,stdout)==1 && fwrite(p,4,n,stdout)==n);}
int main(int argc,char **argv){
    if(argc==2 && argv[1][0]=='t'){static DWORD t[PL_TEXELS]; plTexture(t); put(t,PL_TEXELS); return 0;}
    if(argv[1][0]=='h'){      /* frame, then triangles: own flag and nine floats. h X Y = house at X Y, with its least share */
        static DWORD t_[PL_TEXELS]; float w[12]={0},house[3]={-1}; if(argc==4){plTexture(t_); w[3]=strtof(argv[2],0); w[7]=strtof(argv[3],0);}
        PlFrame f; float t[10]; static PlBits bits,wall; int more[4]; static unsigned short out[4*PLH_N*PLH_N];
        assert(fread(&f,4,6,stdin)==6); if(argc==4) plHouse(w,f.hi[0]-f.lo[0]>f.hi[1]-f.lo[1]?f.hi[0]-f.lo[0]:f.hi[1]-f.lo[1],f.hi[2]-f.lo[2],house); while(fread(t,4,10,stdin)==10) plHold(bits,t[0]>0?wall:0,&f,(const float(*)[3])(t+1));
        plHoldMap(bits,wall,&f,house,out,more); put(out,sizeof out/4); return 0;
    }
    if(argc==23 && argv[1][0]=='n'){
        float v[21],c[24]={0};
        for(int i=0;i<21;i++) v[i]=strtof(argv[2+i],0);
        c[0]=NAN; int ok=plNumbers(v,v[12],v[13],v+17,v+14,1,c); put(c,ok?24:0); return 0;
    }
    int ps=1,in[16],pos,sl[3],sp[4]={-1,-1,-1,-1},col,have=atoi(argv[1]),sun=0; UINT first,temps,smp; DWORD mask[16];
    words=(UINT)fread(raw,4,8192,stdin); assert(words>8 && words<8192);
    int lay=wallScan(raw,words,&first,&temps,in,mask,&pos);
    wallSlots(mask[15],sl);
    for(UINT i=1;i<words && raw[i]!=0xffff;){
        DWORD op=raw[i]&0xffff;
        if(op==0xfffe){i+=1+((raw[i]>>16)&0x7fff); continue;}
        if(op==8 && i+3<words && (raw[i+3]&0x700018ff)==0x20000034) sun=1;
        i+=1+((raw[i]>>24)&15);
    }
    if(plSource(raw,words,&col,&smp)) plSamplers(smp,sl,sp);
    int ok=lay && wallPS(NULL,&ps,have,lay,sun)==&ps;
    UINT n=ok?sunCut(middle,used,final,16384):0;
    int info[9]={lay,sl[0],sl[1],sl[2],sp[0],sp[1],sp[2],sp[3],(int)temps};
    put(info,9); put(middle,ok?used:0); put(final,n); return 0;
}
"""


def build(gfx,exe):
    def defines(src,*prefix):
        return '\n'.join(l.strip() for l in src.splitlines() if l.strip().startswith(prefix))+'\n'
    walls,sun,blades,lit=((gfx/n).read_text() for n in ('walls.h','sun.h','blades.c','lit.h'))
    begin=sun.index('static UINT sunCut(')
    code=DRIVER.replace('#include <string.h>','#include <string.h>\n#include <math.h>')
    code+=defines(sun,'#define SUN_T(','#define SUN_K(')+sun[begin:sun.index('\n}',begin)+2]+'\n'
    code+=defines(blades,'#define SW(','enum { XYZW =','#define OP2(','#define OP3(','#define OP4(')
    code+=defines(lit,'#define LITA ')+lit[lit.index('static int litFind('):]+'\n'+defines(walls,'#define W')
    code+=walls[walls.index('static int wallSlots('):walls.index('static Wsh *wallOf(')]+'#include "plaster_holds.h"\n'+MAIN
    sp.run(['clang','-O1','-std=c11','-Wno-everything','-fsanitize=address,undefined','-fno-sanitize-recover=all','-I',gfx,'-x','c','-','-lm','-o',exe],
           input=code.encode(),check=True,timeout=60)


def blocks(data):
    out=[]
    while data:
        n=struct.unpack('<I',data[:4])[0]; out.append(data[4:4+4*n]); data=data[4+4*n:]
    return out


def variant(exe,raw,have):
    info,middle,final=blocks(sp.check_output([exe,str(have)],input=raw,timeout=20))
    info=struct.unpack('<9i',info)
    return dict(lay=info[0],walls=info[1:4],plaster=info[4:8],temps=info[8],code=middle,shadow=final)


def mask_mips(exe):
    a=np.frombuffer(blocks(sp.check_output([exe,'t'],timeout=20))[0],np.uint32); out=[]; n=256
    while n:
        q=a[:n*n].reshape(n,n); a=a[n*n:]
        out.append(np.stack([q>>16&255,q>>8&255,q&255,q>>24],2).astype(np.float32)/255); n//=2
    return out


def holds(exe,frame,tris,own=0,at=()):
    """Hold map of a house: frame = low and high corner, tris = (n,3,3) in house metres, at = place of the house."""
    t=np.asarray(tris,np.float32).reshape(-1,9); t=np.concatenate([np.broadcast_to(np.float32(own),(len(t),))[:,None],t],1).astype(np.float32)
    a=np.frombuffer(blocks(sp.check_output([exe,'h',*map(str,at)],input=np.float32(frame).tobytes()+t.tobytes(),timeout=60))[0],np.uint16).reshape(256,256)
    return [np.stack([(a>>11)/31,(a>>5&63)/63,(a&31)/31,np.ones(a.shape)],2).astype(np.float32)]


def numbers(exe,world,low,tint,box=(0,0,0,0),high=1e6):
    v=[*world,low,high,*tint,*box]
    b=blocks(sp.check_output([exe,'n',*('%.9g'%x for x in v)],timeout=20))[0]
    return np.frombuffer(b,np.float32).reshape(6,4) if b else None


def count(code):
    a=np.frombuffer(code,np.uint32); i=1; n=tex=0
    while a[i]!=0xFFFF:
        op=a[i]&0xFFFF
        if op==0xFFFE: i+=1+int(a[i]>>16&0x7FFF); continue
        if op not in (0x1F,0x51,0x30,0x2F): n+=1; tex+=op in (0x42,0x5F,0x5D)
        i+=1+int(a[i]>>24&15)
    return n,tex


def valid(code,folder):
    """Compile to SPIR-V and validate. vkd3d cannot map vPos beside nine inputs, so a copy reads v0 instead."""
    a=np.frombuffer(code,np.uint32).copy(); i=1; keep=[a[:1]]
    while a[i]!=0xFFFF:
        op=int(a[i])&0xFFFF; l=(int(a[i])>>16&0x7FFF) if op==0xFFFE else int(a[i])>>24&15; t=a[i:i+1+l]
        pos=[q for q in range(1,l+1) if op not in (0x51,0xFFFE) and (int(t[q])&0x70001FFF)==0x10001000]
        for q in pos: t[q]=int(t[q])&0xFFFFE000|0x10000000&0x70000000
        if not (op==0x1F and pos): keep.append(t)
        i+=1+l
    x,y=Path(folder)/'v.ps',Path(folder)/'v.spv'; x.write_bytes(np.concatenate(keep+[a[i:i+1]]).tobytes())
    for c in (['vkd3d-compiler','-x','d3dbc','-b','spirv-binary','-o',y,x],['spirv-val',y]):
        q=sp.run(c,capture_output=True,text=True)
        if q.returncode: return (q.stderr+q.stdout)[-300:]
    return ''


def box(a):
    out=[a.astype(np.float32)]
    while out[-1].shape[0]>1:
        b=out[-1]; out.append((b[::2,::2]+b[1::2,::2]+b[::2,1::2]+b[1::2,1::2])/4)
    return out


def _level(m,uv):
    n,w=m.shape[:2]; x=uv[...,0]*w-.5; y=uv[...,1]*n-.5; i=np.floor(x); j=np.floor(y)
    fx=(x-i)[...,None]; fy=(y-j)[...,None]; i=i.astype(np.int64); j=j.astype(np.int64)
    a,b,c,d=(m[(j+q)%n,(i+p)%w] for q,p in ((0,0),(0,1),(1,0),(1,1)))
    return (a*(1-fx)+b*fx)*(1-fy)+(c*(1-fx)+d*fx)*fy


def diff(v,axis):
    v=v.astype(np.float32); d=np.empty_like(v)
    if axis: q=v[:,1::2]-v[:,::2]; d[:,::2]=q; d[:,1::2]=q
    else: q=v[1::2]-v[::2]; d[::2]=q; d[1::2]=q
    return d


def sample(mips,uv,lod=None):
    if lod is None:
        n=mips[0].shape[0]; a=diff(uv,1)*n; b=diff(uv,0)*n
        lod=.5*np.log2(np.maximum(np.maximum((a**2).sum(-1),(b**2).sum(-1)),1e-12))
    lod=np.clip(np.nan_to_num(lod),0,len(mips)-1); base=np.floor(lod).astype(int); out=np.zeros(uv.shape[:-1]+(4,),np.float32)
    for l in np.unique(base):
        m=base==l; f=(lod[m]-l)[...,None]; u=uv[m]
        out[m]=_level(mips[l],u)*(1-f)+_level(mips[min(l+1,len(mips)-1)],u)*f
    return out


def run(code,shape,inputs,consts,textures,bools=()):
    """inputs and textures by number. A callable texture gets the raw coordinate."""
    a=np.frombuffer(code,np.uint32); H,W=shape; f=np.float32
    r=[np.zeros((H,W,4),f) for _ in range(32)]; out=[np.zeros((H,W,4),f) for _ in range(4)]
    k={n:np.broadcast_to(np.asarray(v,f),(H,W,4)) for n,v in consts.items()}
    active=[np.ones((H,W),bool)]; i=1; tests=[]
    kind=lambda t:int(t>>28&7|t>>8&0x18)
    def src(t):
        t=int(t); q,n=kind(t),t&0x7FF
        if q==0: v=r[n]
        elif q==1: v=inputs[n]
        elif q==2: v=k[n]
        elif q==17: v=inputs['vPos']
        else: raise ValueError('source type %d'%q)
        v=v[...,[t>>16+2*j&3 for j in range(4)]]; m=t>>24&15
        if m in (11,12): v=np.abs(v)
        return -v if m in (1,12) else v
    def put(t,v):
        t=int(t)
        if t>>20&1: v=np.clip(np.nan_to_num(v),0,1)
        d=(r if kind(t)==0 else out)[t&0x7FF]; m=active[-1]
        v=np.broadcast_to(v if v.ndim==3 else v[...,None],(H,W,4))
        for j in range(4):
            if t>>16+j&1: d[...,j]=np.where(m,v[...,j],d[...,j])
    dot=lambda x,y,n:(x[...,:n]*y[...,:n]).sum(-1)
    with np.errstate(all='ignore'):
        while a[i]!=0xFFFF:
            t=int(a[i]); op=t&0xFFFF
            if op==0xFFFE: i+=1+(t>>16&0x7FFF); continue
            l=t>>24&15; p=a[i+1:i+1+l]; i+=1+l
            if op==0x51: k[int(p[0])&0x7FF]=np.broadcast_to(np.frombuffer(p[1:].tobytes(),f),(H,W,4)); continue
            if op in (0x1F,0x41): continue
            if op==0x28: tests.append(np.full((H,W),(int(p[0])&0x7FF) in bools)); active.append(active[-1]&tests[-1]); continue
            if op==0x29:
                x,y=src(p[0])[...,0],src(p[1])[...,0]; tests.append({1:x>y,2:x==y,3:x>=y,4:x<y,5:x!=y,6:x<=y}[t>>16&7]); active.append(active[-1]&tests[-1]); continue
            if op==0x2A: active[-1]=active[-2]&~tests[-1]; continue
            if op==0x2B: active.pop(); tests.pop(); continue
            if op in (0x42,0x5F):
                uv=src(p[1]); s=textures[int(p[2])&0x7FF]
                put(p[0],s(uv) if callable(s) else sample(s,uv[...,:2],uv[...,3] if op==0x5F else None)); continue
            x=[src(q) for q in p[1:]]
            if op==1: v=x[0]
            elif op==2: v=x[0]+x[1]
            elif op==4: v=x[0]*x[1]+x[2]
            elif op==5: v=x[0]*x[1]
            elif op==6: v=1/x[0][...,3]
            elif op==7: v=1/np.sqrt(np.abs(x[0][...,3]))
            elif op==8: v=dot(*x,3)
            elif op==9: v=dot(*x,4)
            elif op==10: v=np.minimum(*x)
            elif op==11: v=np.maximum(*x)
            elif op==14: v=np.exp2(x[0][...,3])
            elif op==15: v=np.log2(np.abs(x[0][...,3]))
            elif op==0x12: v=x[0]*(x[1]-x[2])+x[2]
            elif op==0x13: v=x[0]-np.floor(x[0])
            elif op==0x20: v=np.abs(x[0][...,3])**x[1][...,3]
            elif op==0x23: v=np.abs(x[0])
            elif op==0x24: v=x[0]/np.sqrt(dot(x[0],x[0],3))[...,None]
            elif op==0x58: v=np.where(x[0]>=0,x[1],x[2])
            elif op==0x5A: v=dot(x[0],x[1],2)+x[2][...,0]
            elif op==0x5B: v=diff(x[0],1)
            elif op==0x5C: v=diff(x[0],0)
            else: raise ValueError('opcode %x'%op)
            put(p[0],v.astype(f))
    return out[0]

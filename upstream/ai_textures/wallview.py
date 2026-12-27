"""wallview.py ВЫХОД.jpg КЛЮЧ_СЛОЯ_1 КЛЮЧ_СЛОЯ_2 [шейдер] — двухслойная стена настоящим кодом врезки из gfx/walls.h, на процессоре: сверху как в последнем коммите, снизу как в рабочей папке. Стена под тремя углами.
Врезка собирается gcc прямо из заголовка, вместо света игры в конце простое смешение слоёв по весу игры: видно форму, а не освещение."""
import sys,os,re,struct,subprocess,tempfile,numpy as np; os.nice(15); sys.path.insert(0,'ai_textures')
from PIL import Image
from ps3 import run
from covers import hd
from steep import keys,hmap,G,CAP
GS=os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood/gfx_sh/'); BL=open('gfx/blades.c').read().split('\n')
TAIL='''OP3(0x42, C | 0xF0000, SW(A, XYZW), 0xA0E40802) OP3(5, E | mX | mY, SW(A, XYZW), SW(c2, XYZW)) OP3(0x42, E | 0xF0000, SW(E, XYZW), 0xA0E40803) { DWORD q9 = 0x20000000 | 129, qA = q9 + 1; OP3(2, S | mW, SW(E, WW), SW(C | NEG, WW)) OP4(4, S | mW, SW(S, WW), SW(c1, ZZ), SW(qA, XX)) OP3(5, S | mW, SW(S, WW), SW(q9, XX)) OP3(2, B | mX, SW(0x10000000 | in[1], XX), SW(c1 | NEG, ZZ)) OP3(2, B | mY, SW(c1, WW), SW(q9, XX)) OP4(4, S | mW, SW(B, XX), SW(B, YY), SW(S, WW)) OP3(2, S | mW | SAT, SW(S, WW), SW(c1, ZZ)) }
 OP4(0x12, C | mX | mY | mZ, SW(S, WW), SW(E, XYZW), SW(C, XYZW)) OP3(5, C | mX | mY | mZ, SW(C, XYZW), SW(W, XX)) OP2(1, C | mW, SW(A, ZZ)) o[m++] = 0x02000001; o[m++] = 0x800F0800; o[m++] = SW(C, XYZW); o[m++] = 0xFFFF; IDirect3DDevice9_CreatePixelShader(d, o, &r); return r;
'''
def code(src,ps,have,lay=4,lit=None):      # байткод врезки
    fn=lambda a,b: src[src.index(a):src.index(b)]
    c='#include <stdio.h>\n#include <string.h>\n#include <stdlib.h>\ntypedef unsigned DWORD,UINT; typedef int HRESULT; typedef unsigned char BYTE; typedef void Dev; typedef struct{int x;} IDirect3DPixelShader9;\n#define Log(...)\nstatic DWORD PS[20000],OUT[20000]; static UINT PSZ; static IDirect3DPixelShader9 one;\n#define IDirect3DPixelShader9_GetFunction(p,a,z) (memcpy(a,PS,PSZ),*(z)=PSZ,0)\n#define IDirect3DDevice9_CreatePixelShader(d,o,r) (memcpy(OUT,o,sizeof OUT<sizeof(o)?sizeof OUT:sizeof(o)),*(r)=&one,0)\n'
    c+='#define WINAPI\n'+(lit or open('gfx/lit.h').read())+'\n'+'\n'.join(l.strip().replace('      #define','#define') for l in BL if re.search(r'#define (OP[234]|SW)\(|^enum \{ XYZW',l.strip()))+'\n'
    c+='\n'.join(l for l in src[:src.index('typedef struct { DWORD key')].split('\n') if l.startswith('#') and 'include' not in l)+'\n'+fn('static int wallSlots','static IDirect3DPixelShader9 *wallPS')
    c+=fn('static IDirect3DPixelShader9 *wallPS','static Wsh *wallOf').replace('    if (mk[0] & 12) OP2(1, A | mZ | mW, SW(uv, XYZW))',TAIL)
    c+='int main(int n,char**v){ FILE*f=fopen(v[1],"rb"); PSZ=fread(PS,1,sizeof PS,f); fclose(f); if(!wallPS(0,&one,atoi(v[3]),atoi(v[4]),1)) return 1; UINT m=0; while(OUT[m]!=0xFFFF) m++; f=fopen(v[2],"wb"); fwrite(OUT,4,m+1,f); fclose(f); return 0; }'
    d=tempfile.mkdtemp(dir=os.environ.get('TMPDIR','/tmp/acb-graphics-lab')); open(d+'/w.c','w').write(c); subprocess.run(['gcc','-w','-O1','-o',d+'/w',d+'/w.c'],check=True); subprocess.run([d+'/w',ps,d+'/o.ps',str(have),str(lay)],check=True); return open(d+'/o.ps','rb').read()
def sem(ps): # номер TEXCOORD у положения точки: его вычитают из глаза c12
    a=struct.unpack('<%dI'%(len(ps)//4),ps); I={}; i=1; pos=None
    while a[i]!=0xffff:
        op=a[i]&0xffff; l=a[i]>>24&15
        if op==0xfffe: i+=1+(a[i]>>16&0x7fff); continue
        if op==0x1f and (a[i+2]&0x70001800)==0x10000000 and (a[i+1]&31)==5: I[a[i+2]&0x7ff]=a[i+1]>>16&15
        if op==2 and pos is None and (a[i+2]&0x7F0018FF)==0x2000000C and (a[i+3]&0x7F001800)==0x11000000: pos=a[i+3]&0x7ff
        i+=1+l
    return I[pos]
def slots(ps):    # куда врезка кладёт карты высот и зерно: свободные гнёзда по порядку wallSlots
    a=struct.unpack('<%dI'%(len(ps)//4),ps); u=set(); i=1
    while a[i]!=0xffff:
        op=a[i]&0xffff
        if op==0xfffe: i+=1+(a[i]>>16&0x7fff); continue
        if op==0x1f and (a[i+2]&0x70001800)==0x20000800: u.add(a[i+2]&15)
        i+=1+(a[i]>>24&15)
    return [x for x in (14,15,7,6,5,4,10,9,8,11) if x not in u][:3]
def view(ps,us,L,T,dep,Wd,yaw,pitch,dist,W=560,H=400,span=.5,lx=1.,sharp=6.,vert=.5,asp=1.,mid=0.):
    p=np.radians(pitch); y=np.radians(yaw); f=np.array([np.sin(p)*np.sin(y),np.sin(p)*np.cos(y),-np.cos(p)]); r=np.cross(f,[0,0,1.]); r/=np.linalg.norm(r); u=np.cross(r,f); X,Y=np.meshgrid(np.linspace(-1,1,W)*span,np.linspace(1,-1,H)*span*H/W); D=f+X[...,None]*r+Y[...,None]*u; o=-f*dist
    t=-o[2]/np.minimum(D[...,2],-1e-3); P=o+D*t[...,None]; one=np.ones((H,W,4),np.float32); v4=lambda a:np.concatenate([a,one[...,:1]],-1).astype(np.float32)
    ip={('TEXCOORD',k):one*0 for k in range(16)}; ip.update({('COLOR',k):one for k in range(4)}); ip['VPOS']=one*0; ip[('TEXCOORD',0)]=v4(np.stack([P[...,0],P[...,1]*asp,P[...,0]],-1)); ip[('TEXCOORD',1)]=one*vert; ip[('TEXCOORD',us)]=v4(P*Wd)
    for j,a in enumerate(([1,0,0],[0,-1,0],[0,0,1])): ip[('TEXCOORD',us+1+j)]=one*np.array(a+[0],np.float32)
    da,db=dep; db/=lx; m=max(da,db); s=np.array([.5,.45,.75]); s/=np.linalg.norm(s); st=18
    c={12:[*(o*Wd),1],52:[*s,0],128:[lx,lx,1,1],129:[sharp,0,0,0],130:[0,0,0,0],217:[.4,.4,11*.9,-.36],218:[7,3.4,-.45,0],219:[1.8,.1,7,.5],220:[m/st,-m/st*asp,1/st,0],221:[.42,22,.5,1],222:[lx,lx,da/m,db/m],223:[-mid*st,-1 if mid else 1,8.8,8.8]}
    img=run(ps,ip,c,T,(H,W)); far=(t*Wd>12)|(D[...,2]>-.02); q=(img[...,:3].clip(0,1)*255); q[far]=70; return q.astype(np.uint8)
VW=eval(os.environ.get('VW','((25,68,.45),(-35,68,.45),(10,35,.4))')); SH=float(os.environ.get('SH','6')); VT=float(os.environ.get('VT','.5'))      # углы и расстояние в долях картинки, резкость края и вес вершин
if __name__=='__main__':
    a,b=int(sys.argv[2],16),int(sys.argv[3],16); ps=GS+(sys.argv[4] if len(sys.argv)>4 else 'c6f168b0')+'.ps'; A=dict(keys()); d=[min(A.get(k,0)*1e-4*G,CAP) for k in (a,b)]; have=(d[0]>0)|(d[1]>0)<<1
    px=lambda k: next(m for m in hd(k) if max(m.shape[:2])<=1024)[...,:4].astype(np.float32)/255; f4=lambda t: t if t.shape[2]==4 else np.concatenate([t,np.ones_like(t[...,:1])],-1)
    T={i:(np.full((4,4,4),.5,np.float32),'wrap') for i in range(16)}; T[2]=(f4(px(a)),'wrap'); T[3]=(f4(px(b)),'wrap')
    sl=slots(open(ps,'rb').read()); print('гнёзда',sl)
    for i,k in ((sl[0],a),(sl[1],b)):
        if A.get(k): T[i]=((lambda h: np.repeat(h[...,None],4,-1).astype(np.float32))(hmap(k,os.environ.get('HDW') or os.path.dirname(GS[:-1])+'/gfx_hd')),'wrap')
    us=sem(open(ps,'rb').read()); was=lambda f: subprocess.run(['git','--git-dir',os.path.expanduser('~/.local/share/acb-build/src.git'),'--work-tree','.','show',os.environ.get('REV','HEAD')+':gfx/'+f],capture_output=True,text=True).stdout; R=[]
    for src,lit in ((was('walls.h'),was('lit.h')),(open('gfx/walls.h').read(),None)):
        q=code(src,ps,have,lit=lit); print('слов',len(q)//4,'карты',have,'глубины',[round(x,3) for x in d]); R.append(np.concatenate([view(q,us,None,T,d,4.,yaw,pit,dist,sharp=SH,vert=VT) for yaw,pit,dist in VW],1))
    Image.fromarray(np.concatenate(R,0)).save(sys.argv[1],quality=92); print(sys.argv[1])

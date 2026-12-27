"""crowntest.py — правка света кипариса настоящим кодом gfx/crownlit.h: собирает её gcc, исполняет до и после на вершинах из игры, сверяет с расчётом crownview.soft и смотрит, что кроме света солнца ничего не изменилось"""
import sys,os,re,struct,subprocess,tempfile,numpy as np; os.environ.setdefault('AC','acb'); sys.path.insert(0,'ai_textures'); import vs3; from crownview import mesh,crown,soft
GS=os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood/gfx_sh/'); src=open('gfx/crownlit.h').read(); f=src[src.index('static IDirect3DVertexShader9 *crownMake'):src.index('typedef struct { IDirect3DVertexShader9 *vs; float v')]
c='''#include <stdio.h>
#include <string.h>
typedef unsigned DWORD,UINT; typedef int HRESULT; typedef void Dev; typedef struct{int x;} IDirect3DVertexShader9; static DWORD IN[4096],OUT[4096]; static UINT nin;
#define Log(...)
static HRESULT IDirect3DVertexShader9_GetFunction(IDirect3DVertexShader9*s,void*a,UINT*z){ memcpy(a,IN,nin); *z=nin; return 0; }
static HRESULT IDirect3DDevice9_CreateVertexShader(Dev*d,const DWORD*o,void*r){ UINT n=0; while(o[n]!=0xFFFF) n++; memcpy(OUT,o,n*4+4); *(void**)r=(void*)OUT; return 0; }
'''+f+'''int main(int n,char**v){ FILE*q=fopen(v[1],"rb"); nin=fread(IN,1,sizeof IN,q); fclose(q); IDirect3DVertexShader9 one; if(!crownMake(0,&one)) return 1; UINT m=0; while(OUT[m]!=0xFFFF) m++; q=fopen(v[2],"wb"); fwrite(OUT,4,m+1,q); fclose(q); return 0; }'''
d=tempfile.mkdtemp(dir='/tmp/acb-graphics-lab'); open(d+'/w.c','w').write(c); subprocess.run(['gcc','-w','-O1','-o',d+'/w',d+'/w.c'],check=True); subprocess.run([d+'/w',GS+'7e5d0e14.vs',d+'/o.vs'],check=True)
bad=0
for nv in (356,516):
    m=mesh(nv); a=m['s0']; e=np.zeros((nv,4),np.float32); col=lambda o:np.stack([a[:,o+2],a[:,o+1],a[:,o],a[:,o+3]],1)/np.float32(255); v2=e.copy(); v2[:,0]=a[:,8:12].copy().view('<f4')[:,0]; v2[:,3]=1; p=np.maximum(m['s1'][:,:8].copy().view('<i2')/np.float32(32767),-1)
    inp={(5,0):col(0),(5,1):col(4),(5,2):v2,(5,4):p.astype(np.float32)}; K={76+j:m['V'][j] for j in range(len(m['V']))}; W=m['W']
    for el,az in ((35,-70),(60,60),(40,170)):
        E,A=np.radians((el,az)); L=np.array([np.cos(E)*np.sin(A),-np.cos(E)*np.cos(A),np.sin(E)]); K.update({0:(1,0,0,0),1:(0,1,0,0),2:(0,0,1,0),3:(0,0,0,1),12:(0,9,1,0),13:(0,0,0,0),96:(0,0,0,0),52:(*L,0),53:(1,1,1,0)}); K.update({8+j:W[j] for j in range(3)}); C=K[212]
        K[250]=(W[0]@np.array([C[0],C[1],0,1]),W[1]@np.array([C[0],C[1],0,1]),.86,.16); K[251]=(.74*L[0],.74*L[1],.24+.26*L[2],.03)
        o=vs3.run(open(GS+'7e5d0e14.vs','rb').read(),inp,K,bools=(0,)); n=vs3.run(open(d+'/o.vs','rb').read(),inp,K,bools=(0,)); P=o[5,2][:,:3]; ax=np.array([K[250][0],K[250][1],0]); want=o[5,4][:,0]*soft(P-ax,L); err=np.abs(n[5,4][:,0]-want).max(); same=max(np.abs(o[k]-n[k]).max() for k in o if k!=(5,4))
        s=n[5,4][:,0]/np.maximum(o[5,4][:,0],1e-6); ok=err<2e-3 and same==0; bad+=not ok; print('крона %d, солнце %d/%d: расхождение с расчётом %.5f, прочие выходы изменились на %g, доля солнца %.2f–%.2f, в среднем %.2f -> %s'%(nv,az,el,err,same,s.min(),s.max(),s.mean(),'дожили' if ok else 'провал'))
sys.exit(bad)

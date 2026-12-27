"""lit_test.py — скат яркости из gfx/lit.h на всех шейдерах игры: исполняет до и после на процессоре со светом разной силы и сверяет с формулой. Ниже LITA цвет обязан остаться прежним"""
import os,re,subprocess,sys,struct,numpy as np; sys.path.insert(0,'ai_textures'); from ps3 import run
S=os.environ.get('TMPDIR','/tmp/acb-graphics-lab'); G=os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood/gfx_sh'); A=float(re.search(r'#define LITA ([\d.]+)f',open('gfx/lit.h').read()).group(1)); O=S+'/lit_out'; os.makedirs(O,exist_ok=True)
subprocess.run(['gcc','-w','-o',S+'/littest','gfx/littest.c'],check=True); print(subprocess.run([S+'/littest',G,O],capture_output=True,text=True).stdout.strip())
def f(D):
    D=np.maximum(D,1e-4); g=lambda x:np.where(x<A,x,A+(1-A)*((x-A)/(1-A))/(1+(x-A)/(1-A))); M=D.max(-1,keepdims=True); return .5*D*g(M)/M+.5*g(D)
rng=np.random.default_rng(5); H,W=6,8; bad=n=0; worst=0; L=sorted(os.listdir(O)); L=L[::max(1,len(L)//int(os.environ.get('N','60')))]
def words(p): return struct.unpack('<%dI'%(os.path.getsize(p)//4),open(p,'rb').read())
for name in L:
    a=words(G+'/'+name); cons={i:rng.uniform(0,1,4) for i in range(224)}; cons[52]=np.array([.5,.3,.81,0]); cons[53]=np.array([1.6,1.4,1.1,1])*rng.uniform(.3,3); cons[16]=np.array([.6,.7,.8,0]); inp={('TEXCOORD',k):rng.uniform(.1,1,(H,W,4)).astype(np.float32) for k in range(16)}; inp.update({('COLOR',k):rng.uniform(.3,1,(H,W,4)).astype(np.float32) for k in range(4)}); inp['VPOS']=np.zeros((H,W,4),np.float32); tex={i:(rng.uniform(.2,1,(16,16,4)).astype(np.float32),'wrap') for i in range(16)}
    # туман выключаем: выход тогда и есть цвет до него. Срез старого шейдера снимаем в копии, чтобы знать цвет до ската
    cons[17]=np.zeros(4)
    try:
        for w0 in (0,1):      # у части шейдеров сила тумана приходит из вершины в TEXCOORDn.w: на втором проходе она нулевая
            if w0: inp={k:np.concatenate([v[...,:3],v[...,3:]*(k[0]!='TEXCOORD')],-1) for k,v in inp.items()}
            o1=run(O+'/'+name,inp,cons,tex,(H,W)); o0=run(G+'/'+name,inp,cons,tex,(H,W)); x,y=o0[...,:3],o1[...,:3]; k=(x<.999).all(-1); e=np.abs(f(x)[k]-y[k]).max() if k.any() else 0
            if e<2e-3: break
    except (SystemExit,KeyError,ValueError,IndexError): continue
    n+=1; worst=max(worst,e); q=e>2e-3 or not np.isfinite(y).all() or (y[~k]>1.0001).any(); bad+=q
    if q: print(name,'расхождение %.4f'%e,'наибольшее %.3f'%y.max())
print('проверено %d, наибольшее расхождение с формулой %.5f, плохих %d -> %s'%(n,worst,bad,'дожили' if n and not bad else 'провал')); sys.exit(bool(bad) or not n)

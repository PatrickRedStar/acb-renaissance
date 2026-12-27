"""sun_test.py — врезка мягкой тени (gfx/sun.h) на шейдерах игры: исполняет до и после на процессоре. Карта теней сплошная (всё открыто или всё закрыто),
поэтому при любой мягкости ответ обязан совпасть с игрой: расхождение значит, что врезка испортила чужой регистр или постоянную. N — сколько шейдеров взять"""
import os,subprocess,sys,struct,numpy as np; sys.path.insert(0,'ai_textures'); from ps3 import run; from multiprocessing import Pool
S=os.environ.get('TMPDIR','/tmp/acb-graphics-lab'); G=os.environ.get('SRC',os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood/gfx_sh')); O=S+'/sun_out'
def one(name):
    rng=np.random.default_rng(abs(hash(name))%2**32 if 0 else int(name[:8],16)); H,W=6,8; worst=0
    cons={i:rng.uniform(0,1,4) for i in range(224)}; cons[52]=np.array([.5,.3,.81,0]); cons[64]=np.full(4,.0022); cons[65]=1-cons[64]; cons[77]=np.full(4,rng.choice([1.3,3.4])); cons[86]=np.array([1/16384,1/4096,0,0])
    for s,o,w in ((82,84,118),(83,85,24.9),(80,81,11),(78,79,5.13)): cons[s]=np.array([1/w,-1/w,-.005,1]); cons[o]=np.array([.5,.5,.5,0])
    inp={('TEXCOORD',k):rng.uniform(.1,1,(H,W,4)).astype(np.float32) for k in range(16)}; inp.update({('COLOR',k):rng.uniform(.3,1,(H,W,4)).astype(np.float32) for k in range(4)}); vp=np.zeros((H,W,4),np.float32); vp[...,0]=np.arange(W)+100; vp[...,1]=np.arange(H)[:,None]+200; inp['VPOS']=vp
    tex={i:(rng.uniform(.2,1,(16,16,4)).astype(np.float32),'wrap') for i in range(16)}; seen=0
    # b15 выбирает четыре TEXLDL s15. Без него игра сравнивает глубину сама в ELSE.
    for flags,lit in (((15,),1.), ((15,),0.), ((),1.), ((),0.)):
        tex[15]=(np.full((4,4,4),lit,np.float32),'clamp'); run.kill=None
        try: a=run(G+'/'+name,inp,cons,tex,(H,W),bools=flags)
        except (SystemExit,KeyError,ValueError,IndexError) as e: return name,None,str(e)[:60]
        for soft,tol in ((0.,.15),(1.,1e9)):      # четыре пробы игры; широкое размытие и пробы близкого предмета
            t=dict(tex); t[13]=(np.tile(np.array([.12,0,0,1],np.float32),(8,8,1)),'clamp'); c=dict(cons); c[205]=np.array([0,tol,640,360]); c[209]=np.array([1/2560,1/1440,soft,.37]); b=run(O+'/'+name,inp,c,t,(H,W),bools=flags); q=np.abs(np.nan_to_num(a,nan=7)-np.nan_to_num(b,nan=7)).max(); worst=max(worst,float(q)); seen+=1
    return name,worst,seen
if __name__=='__main__':
    subprocess.run('rm -rf %s; cd gfx && SAME=1 bash sunall.sh "%s" %s'%(O,G,O),shell=True,check=True); L=sorted(f for f in os.listdir(O) if f.endswith('.ps')); print('врезано шейдеров:',len(L)); L=L[::max(1,len(L)//int(os.environ.get('N','200')))]
    with Pool(int(os.environ.get('P','8'))) as p: R=p.map(one,L,chunksize=4)
    ok=[r for r in R if r[1] is not None]; bad=[r for r in ok if r[1]>2e-3]; err={}
    for r in R:
        if r[1] is None: err[r[2]]=err.get(r[2],0)+1
    print('не исполнились:',err); [print(r) for r in bad[:8]]; print('проверено %d, наибольшее расхождение %.5f, плохих %d -> %s'%(len(ok),max(r[1] for r in ok) if ok else 9,len(bad),'дожили' if ok and not bad else 'провал')); sys.exit(bool(bad) or not ok)

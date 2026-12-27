"""fade_test.py — листва у камеры (gfx/fade.h) на всех шейдерах игры: прогоняет переделанный байткод на процессоре и сверяет, какие точки отсеяны, с формулой. N=сколько шейдеров"""
import os,sys,struct,subprocess,numpy as np; sys.path.insert(0,'ai_textures'); from ps3 import run
S=os.environ.get('TMPDIR','/tmp/acb-graphics-lab'); G=os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood/gfx_sh'); T=S+'/fadetest'; subprocess.run(['gcc','-w','-o',T,'gfx/fadetest.c','-lm'],check=True)
def cone(on,E,H): v=[float(x) for x in subprocess.run([T,'+' if on else '-']+['%.7f'%x for x in (*E,*H)],capture_output=True,text=True,check=True).stdout.split()]; return np.array(v[:4]),np.array(v[4:8]),np.array(v[8:10])
fr=lambda x:x-np.floor(x)
def keep(P,E,C,H,N,j,vp):      # та же формула словами: расстояние до глаза, просвет к герою, узор
    r=E-P; d2=(r*r).sum(-1); s=np.maximum((r*H[:3]).sum(-1),0); a=np.sqrt(d2)*N[0]+N[1]; t=np.clip((d2-s*s)/np.maximum(s*s,.0675)*C[0]+C[1],0,1); b=np.maximum(np.clip((s+H[3])*3,0,1),t)*C[2]+C[3]; q=np.floor(vp+.5); n=fr(fr(fr(q[...,0]*.06711056+q[...,1]*.00583715+j)*52.9829189)+fr(vp[...,1]+.5)); return np.minimum(a,b)-n,n
if __name__=='__main__':
    rng=np.random.default_rng(4); Hh,Ww=24,32; L=sorted(f for f in os.listdir(G) if f.endswith('.ps')); n=bad=ok=0; tot=0; step=max(1,len(L)//int(os.environ.get('N','400')))
    for f in L[::step]:
        o=S+'/fd.ps'
        if subprocess.run([T,G+'/'+f,o],capture_output=True,text=True).stdout.strip()!='ок': continue
        ok+=1; b=open(o,'rb').read(); a=struct.unpack('<%dI'%(len(b)//4),b); i=1; pos=None; ins={}
        while a[i]!=0xFFFF:
            op=a[i]&0xFFFF
            if op==0xFFFE: i+=1+(a[i]>>16&0x7FFF); continue
            l=a[i]>>24&15
            if op==0x1F and (a[i+2]&0x70001800)==0x10000000: ins[a[i+2]&0x7FF]=(a[i+1]&31,a[i+1]>>16&15)
            if op==2 and pos is None and (a[i+2]&0x7F001FFF)==0x2000000C and (a[i+3]&0x7F001800)==0x11000000: pos=a[i+3]&0x7FF
            i+=1+l
        E=rng.uniform(-5,5,3); u=rng.normal(size=3); u/=np.linalg.norm(u); He=E+u*rng.uniform(2,6); on=n%4!=3; C,Hc,N=cone(on,E,He); P=E+(u+rng.normal(size=(Hh,Ww,3))*.25)*rng.uniform(.2,4,(Hh,Ww,1)); P[:3]=2*E-P[:3]; vp=np.zeros((Hh,Ww,4),np.float32); vp[...,0]=np.arange(Ww)+rng.integers(0,2500); vp[...,1]=np.arange(Hh)[:,None]+rng.integers(0,1400); k=rng.integers(0,5); sm=[(0,0),(-.125,-.375),(.375,-.125),(-.375,.125),(.125,.375)][k]; vp[...,0]+=sm[0]; vp[...,1]+=sm[1]; j=float(fr(rng.integers(0,64)*.618034))
        inp={('TEXCOORD',q):rng.uniform(.1,1,(Hh,Ww,4)).astype(np.float32) for q in range(16)}; inp.update({('COLOR',q):np.ones((Hh,Ww,4),np.float32) for q in range(4)}); inp['VPOS']=vp; us,ix=ins[pos]
        for key in list(inp):
            if key==({5:'TEXCOORD',10:'COLOR'}.get(us),ix): inp[key]=np.concatenate([P,np.ones((Hh,Ww,1))],-1).astype(np.float32)
        cons={q:rng.uniform(0,1,4) for q in range(224)}; cons[12]=np.array([*E,1]); cons[208]=C; cons[207]=Hc; cons[206]=np.array([N[0],N[1],j,0]); tex={q:(np.ones((8,8,4),np.float32),'wrap') for q in range(16)}
        run.kill=None
        try: run(G+'/'+f,inp,cons,tex,(Hh,Ww)); own=run.kill; run.kill=None; run(o,inp,cons,tex,(Hh,Ww))      # что отсеивает сама игра
        except (SystemExit,KeyError,ValueError,IndexError): continue
        w,nz=keep(P,E,C,Hc,N,j,vp.astype(np.float64)[...,:2]); sure=(abs(w)>3e-3)&(nz>3e-3)&(nz<1-3e-3);      # у края порога и у перехода 1 -> 0 решает округление
        g=~run.kill; e=(g!=((w>=0)&(True if own is None else ~own)))&sure; n+=1; tot+=sure.sum(); bad+=e.sum(); W=globals().setdefault('WHO',[]); W.append((int(e.sum()),f,k,bool(on),float(w[e].min()) if e.any() else 0,float(w[e].max()) if e.any() else 0,float((~g).mean()),float((w<0).mean())))
    if os.environ.get('V'): W=globals()['WHO']; print('шейдеров с ошибками',sum(x[0]>0 for x in W)); [print(x) for x in sorted(W,reverse=True)[:12]]
    print('листва у камеры: подошло шейдеров %d, проверено %d, точек %d, ошибок %d -> %s'%(ok,n,tot,bad,'дожили' if n>20 and not bad else 'провал')); sys.exit(bool(bad) or n<=20)

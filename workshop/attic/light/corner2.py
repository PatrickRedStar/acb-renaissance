"""Mock-up with known sizes: build 11 against the current layer."""
from scene import *
import runpy,re
A=R/'upstream/gfx/ao';C11=Path(__file__).resolve().parent/"shade11"
def layer(d): return list(runpy.run_path(str(d/'apply.py'))['programs'](A).values())
BL=hlsl((A/'blur.hlsl').read_text());(S11,J11),(SN,JN)=layer(C11),layer(R/'next/shade')
H_=(R/'next/shade/shade_state.h').read_text();K={m[1]:float(m[2]) for m in re.finditer(r'#define (SH_\w+) ([\d.]+)f?',H_)}
def ao(s,code,c,base):
    a=s.go(code,c,{0:s.tex(s.d),1:s.tex(np.concatenate([base,base[...,:1]],-1))})
    for st in((1/s.W,0,0,0),(0,1/s.H,0,0)):a=s.go(BL,{4:st},{0:s.tex(np.nan_to_num(a))})
    return np.nan_to_num(a)
def k11(s,day=1):return {2:(.3,1.8,.5*s.H/TY,.18*s.H),3:(.95+3.05*day,1.2+3.3*day,45,1/90),5:(.6*s.up[0],-.6*s.up[1],0,0),6:(*s.sv,.9*day)}
def kn(s,day=1):return {2:(.3,1.8,.5*s.H/TY,.18*s.H),3:(K['SH_NS']+(K['SH_S']*K['SH_CORNER']-K['SH_NS'])*day,K['SH_NL']+(K['SH_L']*K['SH_CORNER']-K['SH_NL'])*day,45,1/90),5:(.6*s.up[0],-.6*s.up[1],.82+.12*day,.45-.1*day),6:(*s.sv,K['SH_SUN']*day)}
def join(s,code,a,c):
    H,W=c.shape[:2];q=c[:H//4*4,:W//4*4].reshape(H//4,4,W//4,4,3).mean((1,3))**2;q=np.concatenate([q,s.z[:H//4*4:4,:W//4*4:4,None]],-1);e=np.zeros((H//2,W//2,4));e[...,3]=s.z[::2,::2][:H//2,:W//2]
    return s.go(code,{3:(1.2,1.8,45,1/90),4:(4.5,.95,2,1.2),5:(2/W,2/H,0,0)},{0:s.tex(a),1:s.tex(np.concatenate([c,c[...,:1]*0+1],-1)),2:s.tex(e),3:s.tex(q,True)})[...,:3]
if __name__=='__main__':
    s=facade(int(sys.argv[1]),sun=(-.55,-.75,1.05));O=T/'attic/light';c=s.base();a,b=ao(s,S11,k11(s),c),ao(s,SN,kn(s),c);o,n=join(s,J11,a,c),join(s,JN,b,c)
    for f,x in(('m11',o),('m12',n),('m11_a',1-a[...,0]),('m12_a',1-b[...,0])):show(x).save(O/f'sc_{f}.png')
    na,nb=ao(s,S11,k11(s,0),c),ao(s,SN,kn(s,0),c);u=~s.sky;oo,nn=join(s,J11,na,c),join(s,JN,nb,c);L=lambda x:x@np.array([.3,.59,.11]);print('night kept, build11 %.3f new %.3f'%((L(oo)/L(c))[u].mean(),(L(nn)/L(c))[u].mean()))
    X,Y,Z=s.world[...,0],s.world[...,1],s.world[...,2];wall=(abs(Y)<.004)&(abs(s.n[...,1])>.9)
    for name,m in(('under cornice 25 cm',wall&(Z>4.45)&(Z<4.55)&(X<4)),('under sill 14 cm',wall&(Z>5.33)&(Z<5.43)&(X>-4)&(X<-3)),('beside shutter 5 cm',wall&(Z>1.7)&(Z<3.3)&(X>-4.75)&(X<-4.67)),('right of shutter, sun side',wall&(Z>1.7)&(Z<3.3)&(X>-2.34)&(X<-2.3)),('under balcony',wall&(Z>2.8)&(Z<3.05)&(X>5.3)&(X<6.7)),('ground at wall 0-10 cm',(s.n[...,2]>.9)&(Z<.01)&(Y>-.18)&(Y<-.09)&(X>-2)&(X<0)),('ground under cart',(Z<.01)&(X>1.5)&(X<2.8)&(Y<-2.4)&(Y>-3)),('front of cornice',(s.n[...,1]<-.9)&(abs(Y+.25)<.01)&(Z>4.9)&(Z<4.98)),('open wall',wall&(Z>3.9)&(Z<4.2)&(X>-5)&(X<4)),('person',(Y<-3.9)&(Y>-4.3)&(Z>.9)&(X>-.7)&(X<0))):
        print('%-28s n%6d  kept %.2f > %.2f'%(name,m.sum(),(L(o[m])/L(c[m])).mean(),(L(n[m])/L(c[m])).mean()))

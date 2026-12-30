"""Real flame sheets through the module's own FireP bytecode on the CPU: old line against new, no game."""
import sys,os,re,numpy as np
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
T=Path(__file__).resolve().parents[2];R=T.parent;W=T.parent
sys.path[:0]=[str(R/'next/flame'),str(R/'next/plaster'),str(T/'attic/light')]
from apply import patched,compile_ps
import ps3; from dec import img
b,a=patched(R/'upstream/gfx/ao');CODE=[np.array(compile_ps(x),np.uint32).tobytes() for x in (b,a)]
V=W/'night/vault/y8/gfx_hd';src=(R/'upstream/gfx/fire.h').read_text()
FK=[(m[1],int(m[2]),int(m[3]),float(m[4]),*(float(m[i].rstrip('f')) for i in (5,6,7))) for m in re.finditer(r'\{ 0x(\w{8}), (\d), (\d), (-?\d), ([\d.]+f?), ([\d.]+f?), ([\d.]+f?), \d+ \}',src)]
assert len(FK)==13
noise=ps3.box(np.asarray(img(W.parent/'work/night/vault/y8/gfx_hd/noise_fire.tex')[0] if (V/'noise_fire.tex').exists() else img(Path(__import__('os').environ.get('ACB_GAME') or Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood')/'gfx_hd/noise_fire.tex')[0])/255.)
def mips(k):
    im=img(V/(k+'.tex'))[0];w=min(im.size[0],1024);return ps3.box(np.asarray(im.resize((w,w),Image.BOX))/255.)
def layer(code,m,f,mode,n,cell,t):
    k,gx,gy,up,amp,own,br=f;y,x=np.mgrid[:n,:n].astype('f4');u,v=(x+.5)/n,(y+.5)/n
    if up<.5 and up>-.5: v=v
    uv=np.stack([(cell[0]+u)/gx,(cell[1]+v)/gy,0*u,0*u],-1);one=np.ones((n,n,4),'f4')
    c={100:(1/n,1/n,0,0),90:(0,)*4,91:(0,)*4,92:(1,)*4,93:(0,)*4,16:(0,)*4,128:(1,)*4,190:(t,gx,gy,amp),191:(up,own,br*1.55,0),192:(0,0,0,mode)}
    return ps3.run(code,(n,n),{0:one,1:uv,2:one,'vPos':one*0},c,{0:m,8:lambda q:np.ones(q.shape[:-1]+(4,),'f4'),9:noise})
def draw(code,m,f,mode,n,bg,layers=1):
    p=np.full((n,n,3),bg,'f4')
    for i in range(layers):
        o=layer(code,m,f,mode,n,(i%f[1],(i//f[1]+1)%f[2]),.7+.31*i);a=o[...,3:]
        p=o[...,:3]+p*(1-a) if mode else o[...,:3]*a+p*(1-a)
        p=np.clip(p,0,1)
    return p
def ring(p,bg): e=max(1,p.shape[0]//40);q=np.ones(p.shape[:2],bool);q[e:-e,e:-e]=0;return abs(p-np.asarray(bg,'f4'))[q].mean()*255,abs(p-np.asarray(bg,'f4'))[q].max()*255
if __name__=='__main__':
    DAY,NIGHT=(.62,.55,.45),(.05,.06,.08);tiles=[]
    print('sheet mode | edge of the square, mean/max of 255, old > new: day close, night close, night far, 8 layers night | core new/old')
    for f in FK:
        m=mips(f[0])
        for mode in (1,2):
            r=[];
            for bg,n,l in((DAY,256,1),(NIGHT,256,1),(NIGHT,32,1),(NIGHT,128,8)):
                o,w=(draw(c,m,f,mode,n,bg,l) for c in CODE);r.append('%.0f/%.0f>%.1f/%.0f'%(*ring(o,bg),*ring(w,bg)))
                if mode==1 and f[0] in('32760c49','2d860b9d','b19fca8b','97724a46') and n!=32: tiles.append((f[0],o,w))
            oo,ww=draw(CODE[0],m,f,mode,128,(0,0,0)),draw(CODE[1],m,f,mode,128,(0,0,0));s=np.percentile(ww.sum(-1),99)
            print(f[0],mode,'  '.join(r),'| %.2f'%(s/max(np.percentile(oo.sum(-1),99),1e-6)))
    o=Image.new('RGB',(6*260,4*290),(20,20,20));D=ImageDraw.Draw(o)
    for i,(k,x,y) in enumerate(tiles):
        r,c=divmod(i,3)
        for j,q in enumerate((x,y)):
            X=c*520+j*260;o.paste(Image.fromarray((q*255).astype('uint8')).resize((250,250)),(X,r*290+28));D.text((X,r*290+8),k+(' old ' if j==0 else ' new ')+('day','night','night x8')[c],fill='white')
    o.save(T/'attic/light/torch.png')

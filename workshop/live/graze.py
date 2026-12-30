"""graze.py [G ...] : стена вплотную под острым углом настоящим шейдером на процессоре: как было, рост уровня G, без рельефа -> shots/sus.jpg"""
import sys,runpy,shutil,tempfile; from pathlib import Path; R=Path('../..').resolve(); sys.path[:0]=[str(R/'next/plaster'),str(R/'tools')]
import numpy as np, view, ps3; from baseline import overlay; from PIL import Image,ImageDraw
GAME=Path(__import__('os').environ.get('ACB_GAME') or Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'); MAPS=[Path('../textures/melt/maps').resolve(),Path('../build14m/maps').resolve()]
def scene(t,name,grow,flat=False,first=None,plaster='570fea68'):
    g=Path(t)/name; shutil.copytree(R/'upstream/gfx',g); [overlay(g,R/'upstream'/v) for v in ('y8','y9')]
    for l in ('flame','redraw','surfaces','plaster')+(('loops',) if grow is not None else ()): runpy.run_path(str(R/'next'/l/'apply.py'))['apply'](g)
    w=(g/'walls.h').read_text()
    if grow is not None: assert w.count('SW(E, WW), SW(0x20000000 | 215, YY)')==1; (g/'walls.h').write_text(w.replace('SW(E, WW), SW(0x20000000 | 215, YY)','SW(E, WW), '+{0:'SW(0x20000000 | 220, WW)',1:'SW(c1, WW)',1.8:'SW(0x20000000 | 215, YY)',3.2:'SW(0x20000000 | 216, YY)'}[grow]))
    s=view.Scene(g,GAME,MAPS,Path(t)/(name+'.exe'),plaster=plaster,on=False)
    if first:
        def tex(k):
            for d in (*MAPS,GAME/'gfx_r01',GAME/'gfx_hd'):
                if (d/(k+'.tex')).exists(): a,_=view.redraw.read(d/(k+'.tex')); a=a.astype(np.float32)/255; return ps3.box(np.repeat(a[...,None],4,2) if a.ndim==2 else a)
        a,b,c=s.v['walls']; s.tex[2]=tex(first[0]); s.tex[a]=tex('w_'+first[0]); s.tex[0]=tex(first[1])
        import re; wk=(g/'wall_keys.h').read_text(); d=[min(.07,int(re.search(r'0x%s, (\d+)'%k,wk).group(1))*1.8e-4) for k in (first[0],plaster)]; m=max(d); s.c[220]=(m/18,-m/18,1/18,0); s.c[222]=(1,1,d[0]/m,d[1]/m); s.c[217]=(.4*m/d[0],.4*m/d[1],9.9,-.36)
    s.c[129]=(8,)*4; s.c[130]=(.18,)*4
    if flat: s.c[220]=(0,0,1/18,0)
    return s
if __name__=='__main__':
    G=[float(x) for x in sys.argv[1:]] or [1,2,3]; H,W=560,560; rows=[]
    with tempfile.TemporaryDirectory() as t:
        S=[('was',scene(t,'old',None,first=('1edf6f5a','f6e8d6be')))]+[('G=%g'%q,scene(t,'g%d'%i,q,first=('1edf6f5a','f6e8d6be'))) for i,q in enumerate(G)]+[('no relief',scene(t,'flat',None,True,first=('1edf6f5a','f6e8d6be')))]
        for wt in (.05,.15):
            row=[]
            for n,s in S:
                im,P,hit=s.shot((40.3,-.3,1.8),(40.75,0,1.62),(H,W),fov=26,weight=lambda X,Z:0*X+wt); a=Image.fromarray((np.clip(im[...,:3]*1.3,0,1)*255).astype('u1')); ImageDraw.Draw(a).text((4,4),f'{n} w={wt}',fill=(255,255,0)); row.append(np.asarray(a))
            rows.append(np.concatenate(row,1))
    a=Image.fromarray(np.concatenate(rows)); print(a.size); a.save('shots/sus.jpg',quality=92)

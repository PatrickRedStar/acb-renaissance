"""Old and new maps under one light. CPU check of the files, not a game frame."""
import sys,importlib.util as u,numpy as np
from pathlib import Path
from PIL import Image
s=u.spec_from_file_location('r','repo/tools/redraw/redraw.py');r=u.module_from_spec(s);s.loader.exec_module(r)
def lit(d,c,n,size=900):
    a,_=r.read(Path(d)/(c+'.tex'));m,f=r.read(Path(d)/(n+'.tex'));z,_=r.read(Path(d)/('w_'+c+'.tex'))
    q=size; W,H=a.shape[1],a.shape[0]; a=a[:q,:q,:3]/255.;m=m[:q,:q].astype(float)
    x,y=(m[...,3],m[...,1]) if f=='DXT5' else (m[...,0],m[...,1]); x=x/127.5-1;y=y/127.5-1; x=x-x.mean();y=y-y.mean()
    k=np.sqrt(np.clip(1-x*x-y*y,.05,1)); L=np.array([-.72,.42,.55]);L/=np.linalg.norm(L)
    z=r.fit(z[...,None].astype(float),W,H)[:q,:q,0]/255; sh=np.ones_like(z); H=.035*2048
    for i in range(1,30):   # march to the light through the height field
        t=i*2.; sx=int(round(L[0]/L[2]*t)); sy=int(round(-L[1]/L[2]*t))
        sh=np.minimum(sh,1-np.clip((np.roll(z,(-sy,-sx),(0,1))*H-(z*H+t))*.25,0,1))
    dif=np.clip(x*L[0]+y*L[1]+k*L[2],0,1)*sh
    o=a**2.2*(dif[...,None]*np.array([2.5,2.1,1.6])+np.array([.42,.5,.62])*(.55+.9*z[...,None]))
    i=Image.fromarray((np.clip(o,0,1)**(1/2.2)*255).astype(np.uint8)); f=Image.new('RGB',(size,size)); f.paste(i.resize((size,size)) if i.width<size else i); return f
P=[a.split(':') for a in sys.argv[2:]]
S=Image.new('RGB',(len(P)*910,1820))
for i,(c,n) in enumerate(P):
    S.paste(lit('old',c,n),(i*910,0));S.paste(lit('maps',c,n),(i*910,910))
S.save(sys.argv[1],quality=92)

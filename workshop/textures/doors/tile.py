"""tile3x3.jpg: old above new, 3x3, for the atlases whose horizontal bands tile left-right (fan.py sheet covers atlas 0 only)."""
import sys;from pathlib import Path
sys.dont_write_bytecode=True;sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from core import *
from PIL import ImageDraw
ks=['f1349b86','0567e7f1','de47247b','cd779085','e4bb979a','9ca7ec4b'];S=Image.new('RGB',(len(ks)*606,1230));d=ImageDraw.Draw(S)
for i,k in enumerate(ks):
    d.text((i*606+4,2),k+'  3x3, old / new',fill='white')
    for j,p in enumerate((G,D/'maps')):
        a=R.read(p/(k+'.tex'))[0][...,:3];t=Image.fromarray(a).resize((200,200),3)
        for n in range(9):S.paste(t,(i*606+n%3*200,16+j*604+n//3*200))
        e=a.astype(float);print(k,'old new'.split()[j],'left-right step %.1f, usual step %.1f'%(np.abs(e[:,0]-e[:,-1]).mean(),np.abs(e[:,1:]-e[:,:-1]).mean()))
S.save('tile3x3.jpg',quality=92)

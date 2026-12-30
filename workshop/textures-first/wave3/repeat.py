"""repeat.py [KEY...]: visible-repetition numbers, game map against new map.
Contrast left after a blur of side/20 and side/40 (features of about 1/8 and 1/16 tile), for luminance and two hue axes:
std, and the 99.5th percentile of the distance from the mean (single odd stones)."""
import sys;from pathlib import Path
sys.dont_write_bytecode=True;D=Path(__file__).resolve().parent;T=D.parents[1];sys.path.insert(0,str(T.parent/'tools/redraw'))
import redraw as R,numpy as np
G=Path(__import__('os').environ.get('ACB_GAME') or Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood')/'gfx_hd'
def axes(c):return c@np.array([[.3,1,.5],[.59,-1,.5],[.11,0,-1]])   # luminance, red-green, yellow-blue
def stat(c):
    c=axes(R.fit(c.astype(float),1024,1024));o=[]
    for d in (20,40):
        for i in range(3):
            b=R.blur(c[...,i],1024/d);b=np.abs(b-b.mean());o+=[np.sqrt((b*b).mean()),np.percentile(b,99.5)]
    return np.array(o)
def newest(k):return next(p for p in (D/'maps'/(k+'.tex'),D.parent/'wave2/maps'/(k+'.tex'),D.parent/'maps'/(k+'.tex')) if p.exists())
if __name__=='__main__':
    print('key  file | L std p99.5, RG, YB at 1/8 | same at 1/16; each game>new')
    for k in sys.argv[1:]:
        a=stat(R.read(G/(k+'.tex'))[0][...,:3]);b=stat(R.read(newest(k))[0][...,:3])
        print(k,newest(k).parent.parent.name,' '.join('%.1f>%.1f%s'%(x,y,'!' if y>x*1.02+.05 else '') for x,y in zip(a,b)))

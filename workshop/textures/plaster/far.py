"""761bbba0 is 4096x512: four wrapped windows of 1280x512. far.py cut | join. Also puts the old bird back into 8ac24e64."""
import sys;sys.path.insert(0,'..')
from core import *
from fan import HOLE,ATLAS
from PIL import ImageFilter,ImageDraw
K='761bbba0';N,S,O=4,1024,256
a=R.read(G/(K+'.tex'))[0];vis=a[...,3]>=96;old=a[...,:3].copy();old[~vis]=0
def win(x,i):return np.roll(x,-i*S,1)[:,:S+O]
if sys.argv[1]=='cut':
    for i in range(N):
        d=D/K/f'q{i}';d.mkdir(parents=True,exist_ok=True)
        Image.fromarray(win(old,i)).resize((1536,1536),3).save(d/'old.png');(d/'prompt.txt').write_text(ATLAS+spec[K]['text']+HOLE.format('black')+'\n')
else:
    s=np.zeros((512,4096,3));W=np.zeros((1,4096,1));r=np.ones(S+O);r[:O]=np.linspace(0,1,O);r[-O:]=np.linspace(1,0,O);r=r[None,:,None]
    for i in range(N):
        c=np.asarray(Image.open(D/K/f'q{i}/new.png').convert('RGB').resize((S+O,512),3)).astype(float);v=win(vis,i);o=win(old,i)
        c*=o[v].mean(0)/c[v&(c.max(2)>=26)].mean(0)
        x=(np.arange(S+O)+i*S)%4096;s[:,x]+=c*r;W[:,x]+=r
    Image.fromarray((s/W+.5).clip(0,255).astype(np.uint8)).save(D/K/'new.png')
    k='8ac24e64';p=D/k/'painted.png'
    if not p.exists():(D/k/'new.png').rename(p)
    n=Image.open(p).convert('RGB').resize((1024,2048),3);f=Image.fromarray(R.read(G/(k+'.tex'))[0][...,:3])
    # the plain band came out orange: 2/3 of the way back to the old mean
    q=np.asarray(n).astype(float);o=np.asarray(f).astype(float)[1600:1820].mean((0,1));b=q[1600:1820].mean((0,1));y=np.arange(2048);r=np.clip(np.minimum(y-1572,1846-y)/12,0,1)[:,None,None]
    n=Image.fromarray((q*(1+r*((b/3+o*2/3)/b-1))+.5).clip(0,255).astype(np.uint8))
    m=Image.new('L',n.size);ImageDraw.Draw(m).rectangle((444,1092,572,1178),fill=255);Image.composite(f,n,m.filter(ImageFilter.GaussianBlur(7))).save(D/k/'new.png')

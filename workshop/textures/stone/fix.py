"""Hand corrections of three paintings: newN.png -> new.png, then fan.py build."""
import sys;sys.path.insert(0,'..')
from core import R,G
import numpy as np
from PIL import Image,ImageFilter
L=np.array([.3,.59,.11])
def load(p):return Image.open(p).convert('RGB')
def save(c,k):Image.fromarray(c.clip(0,255).astype(np.uint8)).save(k+'/new.png')
def calm(p,keep,warm=(0,0,0)):
    """Keep only a share of the tone difference between blocks; the median holds the block edges."""
    i=load(p);t=np.asarray(i.resize((314,314),3).filter(ImageFilter.MedianFilter(13)).resize(i.size,2)).astype(float)
    # no difference at the tile border: a block cut by it was painted in two colours
    e=np.minimum(np.arange(i.width),np.arange(i.width)[::-1])/(.18*i.width);e=np.minimum(1,e);keep=keep*(e[None]*e[:,None])[...,None]
    return np.asarray(i).astype(float)+(1-keep)*(t.mean((0,1))-t)+np.array(warm)
def soft(c,t,keep):
    """Joints and edges further than t from the stone face keep only a share of the excess: no fake ledges to grab."""
    l=c@L;m=np.asarray(Image.fromarray(l.clip(0,255).astype(np.uint8)).resize((314,314),3).filter(ImageFilter.MedianFilter(13)).resize(l.shape[::-1],2)).astype(float)
    d=l-m;return c+(np.sign(d)*np.maximum(np.abs(d)-t,0)*(keep-1))[...,None]
def surface(k,c,gain,lo,hi):
    """Pores, stains and lichen of the game's own map, brightness only; limits keep out joints and bright spots."""
    a=np.asarray(Image.fromarray(R.read(G/(k+'.tex'))[0][...,:3]).resize((1254,1254),3)).astype(float)@L
    d=a-R.blur(a,40*1254/1024);d=np.where(d>0,hi*np.tanh(d/hi),lo*np.tanh(d/lo));
    l=R.blur(c@L,1.5);j=R.blur(np.clip((R.blur(l,25)-l-7)/8,0,1),4);d*=1-np.clip(j*3,0,1)   # nothing on the joints of the painting
    return (gain*(d-d.mean()))[...,None]
c=soft(calm('0ee03349/new2.png',.33,(5,1,-5)),12,.35)
save(c+surface('0ee03349',c,float(sys.argv[1]) if len(sys.argv)>1 else 1.8,22,16),'0ee03349')
save(soft(np.asarray(load('1edf6f5a/new1.png').filter(ImageFilter.MedianFilter(3))).astype(float),22,.5),'1edf6f5a')   # median thins the curly grain
save(soft(np.asarray(load('a79af94e/new1.png')).astype(float),14,.35),'a79af94e')
save(soft(np.asarray(load('56bcb2a2/new1.png')).astype(float),18,.5),'56bcb2a2')
c=np.asarray(load('c49519ff/new1.png')).astype(float).copy()
def patch(y0,y1,x0,x1,dx):   # copy from dx to the left, soft side and lower edges
    a=np.ones((y1-y0,x1-x0));r=np.linspace(0,1,8);a[:,:8]*=r;a[:,-8:]*=r[::-1]
    if y1-y0>30:a[-12:]*=np.linspace(1,0,12)[:,None]
    c[y0:y1,x0:x1]+=(c[y0:y1,x0-dx:x1-dx]-c[y0:y1,x0:x1])*a[...,None]
patch(0,75,452,498,78);patch(0,7,430,540,130);patch(1240,1254,430,540,130)
save(c,'c49519ff')

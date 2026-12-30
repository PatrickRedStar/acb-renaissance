"""1b8420d8: third painting (try3) with stronger cracks, pores and trowel marks; its curly grain is halved and mixed with the game map's grain.
detail.py GAIN KEEP OLD"""
import sys;sys.path.insert(0,'..')
from core import *
from fan import cpu
g,keep,mix=map(float,sys.argv[1:]);lock=cpu();d=D/'1b8420d8';N=2048
Y=np.array([.3,.59,.11]);c=np.asarray(Image.open(d/'try3.png').convert('RGB').resize((N,N),3)).astype(float)
l=c@Y;grain=l-R.blur(l,5)
# cracks and joints stay: dark along a 41 texel line in some direction, which a short curl is not. Real pores are much darker than the grain.
s=np.clip(R.blur(grain,1.5),-14,14).astype(np.float32);line=np.full((N,N),-99,np.float32)
for a in np.arange(16)*np.pi/16:
    line=np.maximum(line,-sum(np.roll(s,(round(t*np.sin(a)),round(t*np.cos(a))),(0,1)) for t in range(-20,21,2))/21)
z=np.median(line);line=np.clip((line-z-2.2)/2.5,0,1)*(s<-1)
dark=np.clip(R.blur(np.maximum(line,np.clip((-R.blur(grain,2)-17)/6,0,1)),1.5)*1.6,0,1)
f=R.blur(l,5);h=f-R.blur(l,60)
o=R.read(G/'1b8420d8.tex')[0][...,:3]@Y;o=o-R.blur(o,5);o=8*np.tanh(o/8)
new=l-grain*(1-keep)*(1-dark)+mix*o*(1-dark)+9*np.tanh(g*h/9)
c*=(new/np.maximum(l,1))[...,None]
Image.fromarray((c+.5).clip(0,255).astype(np.uint8)).save(d/'new.png')
print('grain std %.2f, old %.2f, kept dark %.1f%%'%(grain.std(),o.std(),dark.mean()*100))

"""Rim round a figure near the eye, at the game's own 2560x1440: each pass on its own, build 11 / 12c / current / a candidate corner.hlsl."""
from corner2 import *
import time
def ghost(a,b,c,d,th=.02):      # a flat cloth: corners in order, double sided
    q=np.array([a,b,c,d],float);return np.array([[q[0],q[1],q[2]],[q[0],q[2],q[3]]])
def hero(W=2560):
    y=-6.;g=np.array([[(-9,-20,0),(9,-20,0),(9,-3,0)],[(-9,-20,0),(9,-3,0),(-9,-3,0)]],float)
    t=[g,box((-9,-3.4,0),(9,-3,.35)),box((-30,6,-8),(30,7,2.2)),np.array([[(-40,-3,-4),(40,-3,-4),(40,40,-4)],[(-40,-3,-4),(40,40,-4),(-40,40,-4)]],float),
       box((-.22,y,1.35),(.22,y+.25,1.75)),box((-.12,y,.1),(-.02,y+.12,1)),box((.06,y,.05),(.16,y+.12,1)),box((-.14,y-.05,0),(-.02,y+.2,.1)),
       ghost((-.2,y-.05,1.5),(.2,y-.05,1.5),(.32,y-.3,.55),(-.5,y-.3,.75)),ghost((-.3,y-.1,.9),(-.1,y-.1,.9),(-.16,y-.16,.2),(-.2,y-.16,.18)),ghost((.05,y-.1,.9),(.3,y-.1,.9),(.36,y-.2,.35),(.2,y-.2,.16))]
    return Scene(np.concatenate(t),(-.35,-9.6,1.95),(.1,-5,1.05),(-.5,.9,.5),W)
class Crop:      # the passes only inside a window, textures stay whole
    def __init__(s,sc,x0,y0,x1,y1):s.s=sc;s.w=(slice(y0,y1),slice(x0,x1))
    def go(s,code,c,t,full):
        k={0:(*P,0,0),1:(TX,TY,1/s.s.W,1/s.s.H)};k.update(c);o=np.array(full,'f4');o[s.w]=np.nan_to_num(run(code,s.s.uv[s.w],k,t,s.s.vp[s.w]));return o
def shade(cr,code,k,c):
    s=cr.s;f=np.stack([0*s.z,s.z,0*s.z,0*s.z+1],-1);a=cr.go(code,k,{0:s.tex(s.d),1:s.tex(np.concatenate([c,c[...,:1]],-1))},f)
    for st in((1/s.W,0,0,0),(0,1/s.H,0,0)):a=cr.go(BL,{4:st},{0:s.tex(a)},a)
    return a

"""The game's own window program (e753e509) on the CPU: wall wood, box wood, leaf, petal; before and after."""
import sys,numpy as np
sys.path.insert(0,sys.argv[1]+'/next/plaster'); import ps3
code=open('run/e753e509.ps','rb').read(); S=(2,2)
def px(rgb,al,vcol,light,c128,c133,c134,shade,night):
    one=lambda *v:np.broadcast_to(np.array(v,'f4'),S+(4,)).copy()
    inp={0:one(.1,.1,0,0),1:one(light,0,0,1),2:one(*vcol,1),3:one(0,0,2,1),4:one(1,0,0,0),5:one(0,0,1,0),6:one(0,-1,0,0),7:one(0,0,0,1),'vPos':one(4,4,0,1)}
    sun=np.array([0,.8,-.6])                       # towards the wall, wall looks at -y
    k={12:(1,-6,2,1),16:(.5,.5,.5,1),17:(1e4,0,0,0),19:(.5,)*4,52:(*(-sun),0),53:((0,)*4 if night else (1.6,1.5,1.3,0)),54:(*sun,0),
       64:(0,)*4,65:(0,)*4,74:(0,0,0,0),77:(1,)*4,86:(1024,1024,0,0),87:(0,0,1,0),88:(0,0,1,1),89:(1e4,1,0,0),103:(1,)*4,115:(1,1,0,0),
       128:c128,129:(20,)*4,130:(.0,)*4,131:(1,)*4,132:(1,)*4,133:c133,134:c134,135:(0,)*4,136:(1,)*4}
    for i in range(78,86): k[i]=(0,)*4
    amb=.12 if night else .55
    for i in range(24,30): k[i]=(amb,amb,amb*1.1,1)
    f=lambda *v:(lambda uv:np.broadcast_to(np.array(v,'f4'),uv.shape[:2]+(4,)).copy())
    tex={0:f(.5,.5,1,1),1:f(*rgb,al),2:f(.8,.6,.35,1),3:f(1,1,1,1),4:f(.5,.6,.7,1),6:f(.5,.5,.5,.5),12:f(0,0,0,0),14:f(1,1,1,1),15:f(*(0 if shade else 1,)*4)}
    return ps3.run(code,S,inp,k,tex,bools=(15,))[0,0,:3]
lum=lambda c:.21*c[0]+.72*c[1]+.07*c[2]
cloth,wood=(.597,.57,.505),(.26,.242,.233); h=(.5,.5,.5,1); one=(1,)*4; lamp,sky,no=(1,)*4,(.4,)*4,(0,)*4
for name,shade,night in (('sun',0,0),('shade',1,0),('night',1,1)):
    w=px(wood,.1,(1,1,1),.8,h,no,no,shade,night); print(name,'wood',round(float(lum(w)),3),end=' | ')
    for t,a,b in (('leaf',(.525,.66,.28),(.345,.424,.22)),('petal',(.88,.42,.5),(.55,.3,.33))):
        o=px(cloth,1,a,.8,one,lamp,sky,shade,night); n=px(cloth,1,b,.8,h,no,no,shade,night); m=px(cloth,1,a,.8,one,no,no,shade,night)
        print(t,'before',round(float(lum(o)),3),'without lamp',round(float(lum(m)),3),'now',round(float(lum(n)),3),end=' | ')
    print()

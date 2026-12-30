"""The rules on an artificial wall: a 10 cm deep, 15 cm high ledge at z=3."""
import numpy as np, holds
def quad(a,b,c,d): return np.array([[a,b,c],[a,c,d]],'f4')
def sheet(o,z0,z1,x0=-1,x1=1): return quad((x0,-o,z0),(x1,-o,z0),(x1,-o,z1),(x0,-o,z1))
def shelf(o,z,x0=-1,x1=1,back=0): return np.concatenate([sheet(o,z-.15,z,x0,x1),quad((x0,-o,z),(x1,-o,z),(x1,-back,z),(x0,-back,z))])
wall=np.concatenate([sheet(0,0,6,-4,4),shelf(.1,3)])
h=dict(a=np.array([-1,-.1,3],'f4'),b=np.array([1,-.1,3],'f4'),n=np.array([0,-1,0],'f4'),kind='ledge',len=2.,out=.1,front=.15,key='')
c=lambda p,**k: holds.covered(h,p,wall,**k)
assert c(sheet(.2,2,4))==1 and c(sheet(.2,2,4),soft=True)==1                 # flat sheet hides it
assert c(sheet(.05,3.5,5))==0 and c(sheet(.2,0,1.5))==0                      # elsewhere on the wall
assert .4<c(sheet(.2,2,4,-1,0))<.7                                           # half of it
drape=np.concatenate([sheet(.03,2,2.8),sheet(.13,2.8,3.05)])
assert c(drape)==1 and c(drape,soft=True)==0                                 # cloth that shows the ledge
assert c(sheet(.13,2.9,3.05),soft=True)==0                                   # cloth ending under the ledge
assert holds.false_hold(shelf(.1,1.5),[h],wall)                              # new sill where nothing is
assert holds.false_hold(shelf(.12,3.05),[h],wall) is None                    # on top of the real one
assert holds.false_hold(sheet(.1,1,2),[h],wall) is None                      # a flat board has no top
print('holds rules OK')

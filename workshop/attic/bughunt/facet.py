# skeptic check of stone-plaster-1: the near-tap factor of sunps.py on a tilted relief facet
# over a flat wall held by the shadow map. Sun space: x,y lateral metres, z to the sun.
import math
def unit(v): l=math.sqrt(sum(c*c for c in v)); return [c/l for c in v]
def slope(n): return (-n[0]/n[2],-n[1]/n[2])          # dz/dx, dz/dy of a plane with normal n
def clamp3(g): return tuple(max(-3,min(3,c)) for c in g)
def factor(inc_deg,tilt,az_deg,d,R,tx,rn,penumbra):
    """inc: sun incidence on the wall; tilt: facet rise/run in wall space; az: direction of the tilt in the wall;
    d: height of the point above the wall plane (m); R: near-tap radius (m). Returns mean of (R.z-R.y+1) over the rotation."""
    i=math.radians(inc_deg); n=[math.sin(i),0,math.cos(i)]            # wall normal
    t1=[math.cos(i),0,-math.sin(i)]; t2=[0,1,0]                       # wall tangents
    a=math.radians(az_deg); m=unit([n[k]-tilt*(math.cos(a)*t1[k]+math.sin(a)*t2[k]) for k in range(3)])
    if m[2]<=0: return None                                           # facet turned away from the sun
    gw=slope(n); gf=clamp3(slope(m)); dg=(gf[0]-gw[0],gf[1]-gw[1])
    bias=.5*tx+.35*rn; lift=d/n[2]
    taps=[(.5,0),(0,.5),(-1,0),(0,-1)]; tot=0; N=360
    for s in range(N):
        c,si=math.cos(2*math.pi*s/N),math.sin(2*math.pi*s/N); lit=0
        for u,v in taps:
            ox,oy=R*(u*c-v*si),R*(u*si+v*c)
            lit+=1 if lift+bias+ox*dg[0]+oy*dg[1]>=0 else 0
        tot+=lit/4
    return tot/N
tx=.0015; rn=.004
print("incidence 45, texel %.1f mm, rn %.1f mm; value = share of the sun term that is kept"%(tx*1e3,rn*1e3))
for name,R in (("full sun, radius rn",rn),("penumbra 7 cm, radius 1.05 cm",.0105),("penumbra 20 cm, radius 3 cm",.03),("penumbra 35 cm, radius 5.25 cm",.0525)):
    print(name)
    for tilt in (.1,.3,.67):
        row=[]
        for d in (0,.005,.01,.02):
            worst=min(f for f in (factor(45,tilt,az,d,R,tx,rn,1) for az in range(0,360,30)) if f is not None)
            row.append("d=%2.0fmm %.2f"%(d*1e3,worst))
        print("   tilt %.2f: "%tilt+"  ".join(row))

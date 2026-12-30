import sys; sys.argv=['x','../..',sys.argv[1] if len(sys.argv)>1 else '../build10/maps']; sys.path.insert(0,'.'); import census as c, numpy as np
for n,h,v,o in c.R:
    z=float(h['a'][2])
    for a,b,k in (('6612_R_01AA','0c66edee',(2.39,3.01,4.2)),('6612_R_01AA','b1ac1478',(4.8,)),('668_R_01A','8737c7d1',(3.0,)),('668_M_01A','9f798707',(4.8,)),('668_M_01A','0567e7f1',(4.2,6.59))):
        if a in n and 'LOD0' in n and h['key']==b and any(abs(z-q)<.02 for q in k): e=v[0] or 0; print(n[10:22],b,h['wall'],'z %.2f out %.2f front %.2f'%(z,h['out'],h['front']),'e/above e/below front/e',*('%.2f'%(e/x) if x else '-' for x in v[1:3]),'%.2f'%(v[3]/e) if v[3] else '-','| old',*('%.3f'%x if x else '-' for x in o),'new',*('%.3f'%x if x else '-' for x in v))

"""cause.py: откуда петли на стене из примера -> sheets/example_cause.jpg. Одно место, один взгляд, меняется только то, где берётся вес смеси для глубины."""
from pom import *
P=[('0b0e13b5',900,800),('8cf6cf8c',640,560),('1edf6f5a',900,900)];K=8;S=Image.new('RGB',(4*455,3*470));d=ImageDraw.Draw(S)
for r,(k,x,y) in enumerate(P):
    a=lev(path(k))[...,3]/255.;w=.6-K*(1-np.median(a))
    for c,(how,ty,mip) in enumerate((('now',0,0),('now',4,0),('soft',4,4),('soft',4,6))):
        q,_=view2(k,'570fea68',w,x,y,112,4,0,ty,k_=K,how=how,mip=mip);S.paste(Image.fromarray(q.clip(0,255).astype('u1')),(c*455,r*470+16));d.text((c*455,r*470+2),f'{k} {nm(k)} + 570fea68: '+('straight view' if not ty else 'grazing view, shader as it is' if how=='now' else f'grazing, depth weight from mip {mip}'),fill='yellow')
S.save(D/'sheets/example_cause.jpg',quality=93)

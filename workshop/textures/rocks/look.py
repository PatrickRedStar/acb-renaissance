"""old colour and alpha side by side, plus wrap error, for choosing prompts"""
import sys;sys.path.insert(0,'..');sys.dont_write_bytecode=True
from core import *
from PIL import ImageDraw
ks=[l for l in open('../keys.txt') if l.startswith('rocks')][0].split()[1:]
for part in range(3):
    kk=ks[part*5:part*5+5];S=Image.new('RGB',(len(kk)*620,1240))
    for i,k in enumerate(kk):
        t,_=R.read(G/(k+'.tex'));c=t[...,:3].astype(float);a=t[...,3]
        g=c.mean(2);f=lambda x,y:np.abs(x-y).mean();
        print(k,'mean',c.mean((0,1)).round(),'seam x %.1f/%.1f y %.1f/%.1f'%(f(g[:,0],g[:,-1]),f(g[:,0],g[:,1]),f(g[0],g[-1]),f(g[0],g[1])),'alpha',np.percentile(a,[1,25,50,75,99]))
        S.paste(Image.fromarray(t[...,:3]).resize((612,612),3),(i*620,16));S.paste(Image.fromarray(a).resize((612,612),3),(i*620,632));ImageDraw.Draw(S).text((i*620,2),k,fill='white')
    S.save(f'look{part}.jpg',quality=90)

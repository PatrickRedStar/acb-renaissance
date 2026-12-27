"""dofview.py ВЫХОД.jpg кадр.jpg — своя наводка (gfx/ao/dofg, dofc) против игровой на процессоре: фон — вырезка кадра далеко, впереди нарисованные ветки в резкости и нерезкое плечо у камеры. Слева резкий кадр, в середине как у игры, справа своя."""
import sys,os,re,struct,numpy as np; os.nice(15); sys.path.insert(0,'ai_textures')
from PIL import Image,ImageDraw
from ps3 import run
def sh(n): return struct.pack('<%dI'%len(d:=[int(x,16) for x in re.findall(r'0x[0-9a-f]+',re.search(r'%s\[\] = \{([^}]*)\}'%n,open('gfx/ao_sh.h').read()).group(1))]),*d)
W,H=640,480; x0,y0=int(os.environ.get('X','1300')),int(os.environ.get('Y','60')); A=float(os.environ.get('A','1')); R=float(os.environ.get('R','18'))
bg=np.asarray(Image.open(sys.argv[2]).convert('RGB').crop((x0,y0,x0+W,y0+H))).astype(np.float32)/255; z=np.full((H,W),60,np.float32)
def lay(poly,wd,col,d):
    m=Image.new('L',(W*4,H*4)); g=ImageDraw.Draw(m); g.line([(x*4,y*4) for x,y in poly],fill=255,width=int(wd*4),joint='curve'); a=np.asarray(m.resize((W,H),Image.BOX)).astype(np.float32)/255; bg[:]=bg*(1-a[...,None])+np.array(col)*a[...,None]; z[a>.5]=d
lay([(-10,430),(200,300),(330,190),(650,60)],34,(.24,.23,.2),6); lay([(330,190),(360,-10)],12,(.24,.23,.2),6); lay([(200,300),(120,-10)],5,(.22,.21,.19),6); lay([(330,190),(500,180),(660,230)],2.5,(.22,.21,.19),6); lay([(520,500),(560,400),(680,330)],120,(.35,.1,.08),1)
f4=lambda c:np.concatenate([c,np.ones_like(c[...,:1])],-1).astype(np.float32); dep=np.repeat((1/z)[...,None],4,-1); w,h=W//2,H//2; half=bg.reshape(h,2,w,2,3).mean((1,3)); a,far,b,near=8,20,4,1.5
con={200:[1/W,1/H,R,0],201:[w,h,1/w,1/h],202:[a,1/(far-a),b,-1/(b-near)],203:[0,A,A,0],2:[0,1,0,0]}; uv=lambda W,H,o:{('TEXCOORD',0):np.stack([(np.arange(W)+o)[None].repeat(H,0)/W,(np.arange(H)+o)[:,None].repeat(W,1)/H]+[np.zeros((H,W))]*2,-1).astype(np.float32)}
g=run(sh('DfG'),uv(w,h,.25),con,{0:(f4(half),'clamp'),2:(dep,'point')},(h,w)); full=run(sh('DfC'),uv(W,H,.5),con,{0:(f4(bg),'clamp'),1:(np.round(g*255)/255,'point'),2:(dep,'point')},(H,W))[...,:3]
q=bg.reshape(H//4,4,W//4,4,3).mean((1,3)); G=np.exp(-np.arange(-6,7)**2/(2*2.5**2)); G/=G.sum()      # как у игры: четверть кадра, гаусс, подмес по глубине
for ax in (0,1): q=sum(np.roll(q,k-6,ax)*G[k] for k in range(13))
q=np.asarray(Image.fromarray((q*255).astype(np.uint8)).resize((W,H),2)).astype(np.float32)/255; k=np.where(z<b,(b-z)/(b-near),(z-a)/(far-a)).clip(0,1)[...,None]*A; game=bg*(1-k)+q*k
o=(np.concatenate([bg,game,full],1).clip(0,1)*255).astype(np.uint8); Image.fromarray(o).save(sys.argv[1],quality=93); print(sys.argv[1],'не число:',int(np.isnan(full).sum()))
if os.environ.get('DBG'):
    L=g[...,:3].sum(-1); m=(L[1:-1,1:-1]<np.minimum.reduce([L[:-2,1:-1],L[2:,1:-1],L[1:-1,:-2],L[1:-1,2:]])-.12); y,x=np.nonzero(m); print('одиночных тёмных точек в половине',len(y))
    for i in range(0,len(y),max(len(y)//6,1)): Y,X=y[i]+1,x[i]+1; print(Y,X,'половина',g[Y-1:Y+2,X-1:X+2,0].round(2).tolist(),'a',g[Y-1:Y+2,X-1:X+2,3].round(2).tolist(),'глубина',z[2*Y-1:2*Y+3,2*X-1:2*X+3].tolist())
    L=full.sum(-1); m=(L[1:-1,1:-1]<np.minimum.reduce([L[:-2,1:-1],L[2:,1:-1],L[1:-1,:-2],L[1:-1,2:]])-.12); y,x=np.nonzero(m); print('в целом кадре',len(y),list(zip(y[:6]+1,x[:6]+1)))
    for i in range(min(3,len(y))): Y,X=y[i]+1,x[i]+1; print('глубина',z[Y-1:Y+2,X-1:X+2].tolist(),'красный',full[Y-1:Y+2,X-1:X+2,0].round(2).tolist())

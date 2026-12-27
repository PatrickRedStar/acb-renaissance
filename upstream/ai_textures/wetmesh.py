"""wetmesh.py ФАЙЛ N — разбор сетки лужи из журнала (модуль с -DWETLOG, строки «сетка-т/и N»): куски, высота, прозрачность, рисунок S/meshN.png"""
import struct,sys,collections,numpy as np
from PIL import Image,ImageDraw
P={};T=[]; N=sys.argv[2]
for l in open(sys.argv[1],errors='ignore'):
    p=l.split()
    if len(p)<4 or p[1]!=N: continue
    if p[0]=='сетка-т': P[int(p[2])]=bytes.fromhex(p[3])
    elif p[0]=='сетка-и': T.append(tuple(map(int,p[2:5])))
V=[]
for i in sorted(P):
    b=P[i]; x,y,z,w=struct.unpack_from('<4h',b,0); k=abs(w)*3.81481e-06; u=struct.unpack_from('<2h',b,20); V.append((x*k,y*k,z*k,u[0]/4096,u[1]/4096,b[19]))
V=np.array(V); par=list(range(len(V)))
def f(a):
    while par[a]!=a: a=par[a]
    return a
for a,b,c in T: par[f(a)]=f(b); par[f(b)]=f(c)
G=collections.defaultdict(list); X2=lambda i,j,k:(V[j,0]-V[i,0])*(V[k,1]-V[i,1])-(V[j,1]-V[i,1])*(V[k,0]-V[i,0])
for i,t in enumerate(T): G[f(t[0])].append(i)
for g,l in G.items():
    vs=sorted({v for i in l for v in T[i]}); q=V[vs]; ar=sum(abs(X2(*T[i]))/2 for i in l)
    print('кусок: треуг %d (%d..%d) вершин %d, x %.2f..%.2f y %.2f..%.2f z %.3f..%.3f площадь %.2f, u %.2f..%.2f v %.2f..%.2f, альфа %s'%(len(l),min(l),max(l),len(vs),*[h(q[:,c]) for c in(0,1,2) for h in(np.min,np.max)],ar,*[h(q[:,c]) for c in(3,4) for h in(np.min,np.max)],dict(collections.Counter(q[:,5].astype(int).tolist()))))
im=Image.new('RGB',(900,900),'white'); d=ImageDraw.Draw(im); lo=V[:,:2].min(0); s=860/(V[:,:2].max(0)-lo).max(); X=lambda i: tuple(20+(V[i,:2]-lo)*s)
for k,(g,l) in enumerate(G.items()):
    for i in l: d.polygon([X(j) for j in T[i]],outline=[(0,0,0),(220,0,0),(0,0,220),(0,150,0)][k%4])
for i in range(len(V)): a=int(V[i,5]); x,y=X(i); d.ellipse((x-5,y-5,x+5,y+5),fill=(a,0,255-a))
im.save(f'/tmp/acb-graphics-lab/mesh{N}.png')

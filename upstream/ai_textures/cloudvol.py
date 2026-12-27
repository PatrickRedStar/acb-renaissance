"""cloudvol.py ВЫХОД.bin — объёмный шум облаков 96x96x96, два канала (A8L8): L крупные клубы (Перлин, изъеденный Ворлеем), A мелкие завитки. Замкнут по всем осям. Заголовок: 'VOL1', ширина."""
import sys,struct,numpy as np
N=96
def worley(n,seed):      # расстояние до ближайшей точки, n ячеек на куб, замкнуто; 1 в центре клуба, 0 на границе
    r=np.random.default_rng(seed); P=r.random((n,n,n,3)); g=(np.arange(N)+.5)/N*n; Z,Y,X=np.meshgrid(g,g,g,indexing='ij'); c=np.stack([Z,Y,X],-1); i=np.floor(c).astype(int); best=np.full((N,)*3,9.,np.float32)
    for a in (-1,0,1):
        for b in (-1,0,1):
            for e in (-1,0,1):
                j=i+(a,b,e); q=P[j[...,0]%n,j[...,1]%n,j[...,2]%n]+j-c; np.minimum(best,(q*q).sum(-1),out=best)
    return 1-np.sqrt(best).clip(0,1)
def perlin(n,seed):
    r=np.random.default_rng(seed); G=r.normal(size=(n,n,n,3)); G/=np.linalg.norm(G,axis=-1)[...,None]; g=(np.arange(N)+.5)/N*n; Z,Y,X=np.meshgrid(g,g,g,indexing='ij'); c=np.stack([Z,Y,X],-1); i=np.floor(c).astype(int); f=c-i; w=f*f*f*(f*(f*6-15)+10); o=0
    for a in (0,1):
        for b in (0,1):
            for e in (0,1):
                h=G[(i[...,0]+a)%n,(i[...,1]+b)%n,(i[...,2]+e)%n]; d=(h*(f-(a,b,e))).sum(-1); o=o+d*np.abs(1-a-w[...,0])*np.abs(1-b-w[...,1])*np.abs(1-e-w[...,2])
    return o
def norm(a,lo=1,hi=99): x,y=np.percentile(a,[lo,hi]); return ((a-x)/(y-x)).clip(0,1)
if __name__=='__main__':
    p=norm(sum(perlin(4*2**k,k+1)*.5**k for k in range(4))); w=norm(worley(6,11)*.625+worley(12,12)*.25+worley(24,13)*.125); L=norm((p-(w-1))/(1-(w-1)))      # как у облаков в современных играх: Перлин даёт связность, Ворлей — клубы
    A=norm(worley(8,21)*.6+worley(16,22)*.28+worley(32,23)*.12); o=np.stack([(L*255+.5).astype(np.uint8),(A*255+.5).astype(np.uint8)],-1); open(sys.argv[1],'wb').write(b'VOL1'+struct.pack('<I',N)+o.tobytes()); print(o.shape,'среднее',L.mean().round(3),A.mean().round(3),'байт',o.nbytes)

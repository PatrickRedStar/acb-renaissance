"""fix.py [ПАПКА_КАРТ | hd]: тонкие детали вырезных карт (решётки, крест, перила) не пропадают вдали.
Альфа уменьшенных уровней у нас взята из HD-набора: она мягкая и подогнана так, чтобы доля непрозрачного по ВСЕЙ карте сходилась на пороге 128. Тонкое при этом проиграло
толстому, а на порогах выше 128 решётка пропадала целиком. У игры на этих уровнях альфа резкая и тонкое цело, поэтому берём её альфу того же размера как есть.
Множитель альфы не годится: общая доля и так верна. Уровень 0, цвет, уровни крупнее карты игры и мельче 16 точек не меняются. -> maps/, before_after.jpg, report.tsv
hd: то же для карт gfx_hd, которых нет в установленном наборе -> maps_hd/, before_after_hd.jpg, report_hd.tsv"""
import sys,os,io,re,json,struct,zlib,gzip,glob;from pathlib import Path
for v in('OPENBLAS_NUM_THREADS','OMP_NUM_THREADS'):os.environ[v]='1'
D=Path(__file__).resolve().parent;T=D.parents[1];sys.dont_write_bytecode=True;sys.path[:0]=[str(T.parent/'upstream/ai_textures')]
from forge import entries;from datafile import chunks;from repack import parse,D as HEAD,FOURCC
import numpy as np;from PIL import Image,ImageDraw,ImageFont;from concurrent.futures import ProcessPoolExecutor
GA=Path(__import__('os').environ.get('ACB_GAME') or Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood');HD=sys.argv[1:]==['hd'];E='_hd' if HD else ''
IN=GA/'gfx_hd' if HD else Path(sys.argv[1]) if len(sys.argv)>1 else T/'build14f/maps';OUT=D/f'maps{E}';SET=T/'build14f/bundle/gfx_r01'
N=json.load(open(T/'night/names.json'))
KILL={'087470b8','54a8be2d','cb6de912','bfc53d9b','1958b10b','ae9f3ac1'}   # шейдеры глубины: texkill по (альфа * прозрачность вершины - c31.x)
VEG=re.compile('veg|root|grass_01a_alpha',re.I)   # по имени: в записях кадров их нет, поэтому правим только явную потерю
REF=(78,128,160)    # пороги игры по замерам fixalpha.py
def pic(f,w,h,p):return np.asarray(Image.open(io.BytesIO(struct.pack('<4s7I44x2I4s5I4I4x',b'DDS ',124,0x81007,h,w,0,0,1,32,4,f,0,0,0,0,0,0x1000,0,0,0)+p)).convert('RGBA'))
def levels(w,h,f,n,p):
    q=0
    for l in range(n):
        x,y=max(w>>l,1),max(h>>l,1);c=((x+3)//4)*((y+3)//4)*(8 if f==b'DXT1' else 16);yield x,y,p[q:q+c];q+=c
def read(b):w,h,f,n=struct.unpack('<2I4sI',b[4:20]);return w,h,f,n,list(levels(w,h,f,n,b[20:]))
def forge(a):
    fo,want=a;out={};f,e,_=entries(str(GA/fo))
    for o,i,s in e:
        f.seek(o);raw=f.read(0x1b8+s)
        if raw[:8]!=b'FILEDATA':continue
        try:c=chunks(raw)
        except Exception:continue
        if len(c)<2:continue
        q=0
        for k in range(struct.unpack_from('<H',c[0][1])[0]):
            z=struct.unpack_from('<II',c[0][1],2+10*k)[1];r=c[1][1][q:q+z];q+=z
            if r[:4]!=b'\x17\xe9\xb7\xa2' or (key:='%08x'%zlib.crc32(r)) not in want:continue
            b,w,h,fmt,m,size=parse(r)
            if fmt in(3,4,5):out[key]=(fmt,[(x,y,p,pic(FOURCC[fmt],x,y,p)[...,3]) for x,y,p in levels(w,h,FOURCC[fmt],m,r[b+HEAD:b+HEAD+size])])
    return out
def up(a,n=4):      # билинейная выборка с повтором, как у видеокарты
    a=a.astype(np.float32)
    for ax in(0,1):
        a=np.moveaxis(a,ax,0);h=len(a);p=(np.arange(h*n)+.5)/n-.5;i=np.floor(p).astype(int);f=(p-i)[:,None].astype(np.float32);a=np.moveaxis(a[i%h]*(1-f)+a[(i+1)%h]*f,0,ax)
    return a
def lost(m,g):      # по порогам: (потеряно, лишнее) в долях непрозрачного у игры
    M,G=up(m),up(g);return {t:(((G>=t)&(M<t)).sum()/max((G>=t).sum(),1),((M>=t)&(G<t)).sum()/max((G>=t).sum(),1)) for t in REF}
def block(a,fmt,raw):   # 8 байт альфы на блок 4x4
    if fmt==5:return np.frombuffer(raw,np.uint8).reshape(-1,16)[:,:8]
    h,w=a.shape;px=a.reshape(h//4,4,w//4,4).swapaxes(1,2).reshape(-1,1,16).astype(int);best=np.full(len(px),1e18);out=np.zeros((len(px),8),np.uint8);side=lambda v:sum((v>=t).astype(int) for t in REF)
    for i in range(0,256,17):       # альфа игры кратна 17, в блоке DXT5 до 8 значений: ошибка по порогам дороже ошибки по величине
        for j in range(0,256,17):
            v=[i,j]+([((7-n)*i+n*j)//7 for n in range(1,7)] if i>j else [((5-n)*i+n*j)//5 for n in range(1,5)]+[0,255]);v=np.array(v).reshape(1,8,1);e=(px-v)**2+20000*np.abs(side(px)-side(v));n=e.argmin(1);e=e.min(1).sum(1);z=e<best;best[z]=e[z]
            bits=(n.astype(np.uint64)<<np.arange(0,48,3,dtype=np.uint64)).sum(1,dtype=np.uint64);out[z,0]=i;out[z,1]=j;out[z,2:]=bits.astype('<u8').view(np.uint8).reshape(-1,8)[z,:6]
    return out
def one(a):
    k,(fmt,og),sure=a;u,v=(.05,.2) if sure else (.2,.4);b=(IN/f'{k}.tex').read_bytes();w,h,f,n,L=read(b);og={(x,y):(p,al) for x,y,p,al in og};A=[pic(f,x,y,p)[...,3] for x,y,p in L]
    R=[(l,x,y,lost(A[l],og[x,y][1])) for l,(x,y,p) in enumerate(L) if (x,y) in og and max(x,y)>=16 and min(x,y)>=4]
    if not R or R[0][3][78][0]>.06 or R[0][3][128][1]>.06:return k,fmt,'другая форма',R,[]     # листва перерисована: рисунок игры на неё не ляжет, а доля у неё подогнана раньше
    if HD and max(r[128][0] for l,x,y,r in R if min(x,y)>=8)<=.1:return k,fmt,'совпадает',R,[]
    if HD and re.search('hair',N[k][0],re.I):return k,fmt,'смешивание',R,[]     # волосы игра рисует полупрозрачными (hairz.h), в проходе с отсечением их нет
    bad=[l for l,x,y,r in R if max(r[78][0],r[128][0])>u and max(x,y)>=32 or r[160][0]>v]
    if not bad:return k,fmt,'совпадает',R,[]
    out=[];ls=[l for l,*_ in R if l>=bad[0]]
    for l,(x,y,p) in enumerate(L):
        if l in ls:v=np.frombuffer(p,np.uint8).reshape(-1,16).copy();v[:,:8]=block(og[x,y][1],fmt,og[x,y][0]);p=v.tobytes()
        out.append(p)
    OUT.mkdir(exist_ok=True);t=OUT/f'{k}.tmp';t.write_bytes(b[:20]+b''.join(out));os.replace(t,OUT/f'{k}.tex');return k,fmt,'исправлено',R,ls
def check(k,fmt,og,ls):
    """уровень 0, цвет и размер прежние, вне ls альфа прежняя, на ls доля и рисунок как у игры"""
    a,b=(IN/f'{k}.tex').read_bytes(),(OUT/f'{k}.tex').read_bytes();assert len(a)==len(b) and a[:20]==b[:20],k;w,h,f,n,L=read(a);M=read(b)[4];og={(x,y):al for x,y,_,al in og};e=s=0
    assert L[0][2]==M[0][2] and 0 not in ls,k
    for l,((x,y,p),(_,_,q)) in enumerate(zip(L,M)):
        c,d=[np.frombuffer(z,np.uint8).reshape(-1,16) for z in(p,q)];assert np.array_equal(c[:,8:],d[:,8:]),(k,l,'цвет')
        if l not in ls:assert p==q,(k,l);continue
        z=pic(f,x,y,q)[...,3];g=og[x,y];e=max(e,*(abs((z>=t).mean()-(g>=t).mean()) for t in(64,*REF,191)));s=max(s,*(v[0] for v in lost(z,g).values()))
    assert (e<=.02 and s<=.09) if fmt==4 else e==s==0,(k,e,s);return e,s     # 4 бита альфы игры в DXT5 ложатся не точно, остальное точь-в-точь
def sheet(F):
    """по строке на карту: игра | было | стало, один уровень, билинейно, отсечение по порогу"""
    Z=(('5eaa470a',128,None,128,'атлас дальних домов RMA_BOT'),('62c2c097',256,None,160,'кружево Пантасилеи'),('14c9e82a',32,None,160,'кресты кардинала'),('d98894ee',32,None,128,'украшения'),('4e70486c',32,None,160,'механизмы Леонардо'),('207240be',32,None,160,'меч')) if HD else (('a272e01f',256,(100,64,206,172),128,'атлас дальних домов: крест (слева), решётка (справа внизу)'),('2664fb97',32,None,128,'GEN_Treillis: решётка'),('2664fb97',16,None,160,'она же, дальше'),('0459d741',16,None,128,'RMA_CS_Treillis_02A'),('efe8183c',128,None,160,'GEN_MetalOrnament'),('6df5b969',64,None,128,'GEN_Atlas_Alpha_2SD: мелкие вещи'),('c972dd49',128,None,128,'GEN_Metal_Grids'))
    Z=[z for z in Z if z[0] in F];s=300;c=Image.new('RGB',(3*s+40,len(Z)*(s+26)+22),'white');d=ImageDraw.Draw(c);ft=ImageFont.truetype(os.popen("fc-match -f '%{file}' sans:lang=ru").read(),13)
    for i,t in enumerate(('ИГРА (альфа игры, цвет наш)','БЫЛО','СТАЛО')):d.text((10+i*(s+10),4),t,'black',font=ft)
    for j,(k,q,cr,t,name) in enumerate(Z):
        g=next(al for x,y,_,al in F[k][1] if max(x,y)==q);y0=22+j*(s+26);d.text((10,y0+s+4),'%s %s, уровень %d, порог %d'%(k,name,q,t),'black',font=ft)
        for i,p in enumerate((None,IN,OUT)):
            w,h,f,n,L=read(((p or IN)/f'{k}.tex').read_bytes());m=pic(f,*next(z for z in L if max(z[:2])==q));al=g if p is None else m[...,3];u=up(al,8)>=t
            v=np.where(u[...,None],np.repeat(np.repeat(m[...,:3],8,0),8,1),[150,195,235]).astype(np.uint8)
            if cr:v=v[cr[1]*8:cr[3]*8,cr[0]*8:cr[2]*8]
            elif v.shape[0]>4*v.shape[1]:v=np.concatenate(np.split(v,4),1)
            c.paste(Image.fromarray(v).resize((s,s),Image.BOX if v.shape[0]>s else 0),(10+i*(s+10),y0))
    c.save(D/f'before_after{E}.jpg',quality=93)
if __name__=='__main__':
    cut=set()
    for f in glob.glob(str(T/'night/shots/*.draws.gz')):
        for l in gzip.open(f,'rt'):
            if ' сост ' in l and l.split(' ps ')[1][:8] in KILL:cut.add(l.split(' текст ')[1].split()[0].zfill(8))
    have={p.stem for p in IN.glob('*.tex') if p.stem in N and not (HD and (SET/p.name).exists()) and p.open('rb').read(16)[12:]==b'DXT5'};O={}
    with ProcessPoolExecutor(4) as ex:
        for o in ex.map(forge,[(p.name,have) for p in sorted(GA.glob('DataPC*.forge'))]):
            for k,v in o.items():O.setdefault(k,v)
        F={k:v for k,v in O.items() if v[0]==3 or not HD and (k in cut or 'treilli' in N[k][0] or VEG.search(N[k][0]) and .02<(v[1][0][3]>=128).mean()<.98)};X=sorted(ex.map(one,[(k,v,v[0]==3 or k in cut or 'treilli' in N[k][0]) for k,v in F.items()]))
    for p in OUT.glob('*.tex'):
        if p.stem not in {x[0] for x in X if x[4]}:p.unlink()
    with open(D/f'report{E}.tsv','w') as t:
        t.write('ключ\tимя\tитог\tуровни исправлены\tуровень: потеряно на порогах 78/128/160, % непрозрачного у игры\tпосле: разница доли, потеряно\n')
        for k,fmt,what,R,ls in X:
            if HD and what=='совпадает':continue
            e=check(k,fmt,F[k][1],ls) if ls else None
            t.write('\t'.join([k,N[k][0],what,','.join(str(max(x,y)) for l,x,y,_ in R if l in ls),' '.join('%d:%.0f/%.0f/%.0f'%(max(x,y),*(100*r[z][0] for z in REF)) for l,x,y,r in R),'%.3f %.3f'%e if e else ''])+'\n')
    sheet(F);print('с альфой игры',len(O),'вырезных',len(X),{w:sum(x[2]==w for x in X) for w in('исправлено','совпадает','другая форма','смешивание')},'проверка пройдена')

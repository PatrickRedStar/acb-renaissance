"""sunps.py подготовка.bin -> gfx/sun_ps.h: кусок ps_3_0 для врезки в шейдеры игры (gfx/sun.h).
Регистры условные: r0.. временные, r4 — итог, c1024.. свои постоянные, v0 — место в осях солнца. Настоящие номера ставит sun.h."""
import os,re,struct,sys,math
TAN=float(re.search(r'#define TAN ([\d.]+)',open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'soft.hlsl')).read()).group(1))
RAISE=.3/(1.32*TAN)      # широкие пробы ищут только предметы выше трети расстояния до того, чья это полутень (ширина в soft.hlsl = 1.32*TAN*расстояние)
NF=int(os.environ.get('NF','8'))      # проб размытия. На точку экрана их вчетверо больше: четыре подвыборки, у каждой свой поворот
a=struct.unpack('<%dI'%(len(open(sys.argv[1],'rb').read())//4),open(sys.argv[1],'rb').read()); C=[]; o=[]; m={}; i=1; nt=0
ty=lambda t:(t>>28&7)|(t>>8&0x18)
def tok(t,k,n): return t&~0x70001FFF|0x80000000|(k&7)<<28|(k>>3)<<11|n
LINK=6      # итоги подготовки: B X Y K. Меньше регистров — больше шейдеров подходит
def body(l):
    global nt
    r=[]
    for t in l:
        k,n=ty(t),t&0x7ff
        if k==0: nt=max(nt,n+1); r.append(t)
        elif k==2 and n in m: r.append(tok(t,2,1024+m[n]))
        elif k==8: r.append(tok(t,0,LINK+n))
        else: r.append(t)
    return r
while a[i]!=0xffff:
    op=a[i]&0xffff
    if op==0xfffe: i+=1+(a[i]>>16&0x7fff); continue
    l=a[i]>>24&15; p=a[i+1:i+1+l]
    if op==0x51: m[p[0]&0x7ff]=len(C); C.append(p[1:])
    elif op!=0x1f: o+=[a[i]]+body(p)
    i+=1+l
assert nt<=LINK,('временных',nt)
f=lambda *v:struct.unpack('<4I',struct.pack('<4f',*v))
def con(*v): C.append(f(*v)); return 1023+len(C)
SW=dict(x=0,y=0x55,z=0xaa,w=0xff,xyzw=0xe4)
def D(r,mk='xyzw'): return 0x80000000|sum(1<<16+'xyzw'.index(c) for c in mk)|r
def S(r,sw='xyzw',neg=0,k=0): return 0x80000000|SW[sw]<<16|neg<<24|(k<<28)|r
def c(r,sw='xyzw'): return S(r,sw,0,2)
def op(n,*t): o.extend([len(t)<<24|n,*t])
MOV,ADD,MAD,MUL,MIN,MAX,LDL=1,2,4,5,10,11,0x5f
B,X,Y,K=range(LINK,LINK+4); P,T,U,R=0,1,2,4      # R.x — итог
SMP=0xA0E4080F      # s15
c1=con(0,1,.15,0); c2=con(.35,.5,.004,RAISE); c3=con(1.5,.25,1/NF,0)
def taps(pts,sc,fold):      # точки парами в одной постоянной
    for i in range(0,len(pts),2):
        q=pts[i:i+2]+[(0,0)]*(2-len(pts[i:i+2])); k=con(*q[0],*q[1]); op(MUL,D(U),c(k),sc)
        for j in range(min(2,len(pts)-i)):
            op(MAD,D(T),S(X),S(U,'xz'[j]),S(P)); op(MAD,D(T),S(Y),S(U,'yw'[j]),S(T)); op(LDL,D(T),S(T),SMP); fold(i+j)
pol=lambda r,t:(r*math.cos(t),r*math.sin(t)); GA=math.pi*(3-5**.5)
op(MOV,D(P),S(B)); op(MOV,D(R),c(c1,'x'))
HARD=[pol(.5 if i<2 else 1,i*math.pi/2) for i in range(4)]
def hardz(r): op(MUL,D(r,'z'),S(K,'w'),c(c2,'y')); op(MAD,D(r,'z'),S(K,'x'),c(c2,'x'),S(r,'z')); op(MAD,D(r,'z'),S(r,'z'),S(K,'z'),S(B,'z'))
o.extend([2<<24|1<<16|0x29,S(K,'y'),S(K,'x')])      # if_gt: точка в полутени — размываем на её ширину
op(MAD,D(P,'z'),S(K,'w'),c(c3,'x'),c(c2,'z')); op(MAD,D(P,'z'),S(K,'y'),c(c2,'w'),S(P,'z')); op(MAD,D(P,'z'),S(P,'z'),S(K,'z'),S(B,'z'))
taps([pol(math.sqrt((i+.5)/NF),i*GA) for i in range(NF)],S(K,'y'),lambda i:op(MAD,D(R,'x'),S(T,'x'),c(c3,'z'),S(R,'x')))
# столб или стена рядом не размываются вместе с далёким домом: четыре пробы у самой точки закрыты, а выше трети расстояния открыты — значит, закрывает близкий предмет, его тень ложится поверх. Он не дальше трети расстояния, поэтому и мягкость не больше трети, берём половину этого
op(MUL,D(R,'w'),S(K,'y'),c(c1,'z')); op(MAX,D(R,'w'),S(R,'w'),S(K,'x')); op(MOV,D(R,'y'),c(c1,'x')); taps(HARD,S(R,'w'),lambda i:op(MAD,D(R,'y'),S(T,'x'),c(c3,'y'),S(R,'y')))
op(MOV,D(P),S(B)); hardz(P); op(MOV,D(R,'z'),c(c1,'x')); taps(HARD,S(R,'w'),lambda i:op(MAD,D(R,'z'),S(T,'x'),c(c3,'y'),S(R,'z')))
op(ADD,D(R,'y'),S(R,'z'),S(R,'y',1)); op(ADD,D(R,'y'),S(R,'y'),c(c1,'y')); op(MUL,D(R,'x'),S(R,'x'),S(R,'y'))
o.append(0x2a)      # иначе четыре пробы, как у игры
hardz(P)
taps(HARD,S(K,'x'),lambda i:op(MAD,D(R,'x'),S(T,'x'),c(c3,'y'),S(R,'x')))
o.append(0x2b)
open(sys.argv[2],'w').write('/* сделано gfx/ao/sunps.py */\n#define SUNR %d\n#define SUNT %d\nstatic const DWORD SunC[][4] = { %s };\nstatic const DWORD SunB[] = { %s };\n'%(R,LINK+4,', '.join('{ '+', '.join('0x%08x'%x for x in q)+' }' for q in C),', '.join('0x%08x'%x for x in o))); print('тень солнца: %d слов, %d постоянных, подготовке нужно %d регистров'%(len(o),len(C),nt))

"""walk.py МИНУТ ИМЯ : ходок по городу для поиска артефактов. Нужен модуль с координатами (walkbuild.sh): строка «ГДЕ x y z fx fy час» в gfx_log.txt.
Держит W, поворачивает мышью туда, где ещё не был; упёрся - помечает клетку и отворачивает. Кадры shots/ИМЯ_N.jpg, журнал walk-ИМЯ.tsv, пройденное и опасные места (вход, задание, сцена) walk.json.
Выход: 0 время вышло, 2 окно игры не активно, 3 сцена или помещение, 4 игра закрылась. walk.py test - проверка на нарисованном городе, без игры."""
import json,math,os,random,re,subprocess,sys,time
L=os.path.dirname(os.path.abspath(__file__)); G=(os.environ.get('ACB_GAME') or os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))+'/gfx_log.txt'; CELL=4.; RUN='RUN' in os.environ
turn=lambda a,b:(b-a+math.pi)%(2*math.pi)-math.pi
cell=lambda x,y:(int(x//CELL),int(y//CELL))

def choose(x,y,h,seen,bad,rnd,step=3):
    """Курс из 16: меньше пройденного и помеченного впереди на 24 м, при равенстве ближе к нынешнему."""
    best=None
    for i in range(16):
        a=i*math.pi/8; cost=.35*abs(turn(h,a))/math.pi+.1*rnd.random()
        for k in range(1,9):
            c=cell(x+step*k*math.cos(a),y+step*k*math.sin(a))
            if c in bad: cost+=sum(12/j for j in range(k,9)); break      # за стеной не видно: что там не пройдено, не манит
            cost+=min(seen.get(c,0),20)*.5/k
        if best is None or cost<best[0]: best=(cost,a)
    return best[1]

def walk(io,minutes,seen,bad,rnd,run=False,to=None):      # run: бег с паркуром, стены не преграда, курс держится дольше
    """io: pos()->(x,y,z,курс,час)|None, yaw(рад), go(bool), shot(пометка), sleep(с), now(), alive(), focus(), inside()"""
    step,hold=(9,9) if run else (3,3); t1=io.now()+60*minutes; x,y,z,h,_=io.pos(); goal=h; mark=(x,y,io.now(),z); last=(x,y); shot=(x,y); plan=io.now(); far=(x,y,io.now()); calm=0; ts=io.now(); lost=hit=0; thit=-99; io.go(True)
    try:
        while io.now()<t1:
            io.sleep(.25)
            if not io.alive(): return 4
            if not io.focus(): return 2
            p=io.pos()
            if p is None or io.inside() or math.hypot(p[0]-last[0],p[1]-last[1])>25:      # координаты молчат, травы нет или скачок: сцена, помещение, загрузка
                lost+=1; io.go(False)
                if lost>24 or (p and math.hypot(p[0]-last[0],p[1]-last[1])>25): bad[cell(*last)]='вход'; io.shot('ВХОД'); return 3
                continue
            if lost: lost=0; io.go(True)
            if run and p[2]<-2.2: bad.setdefault(cell(p[0],p[1]),'вода')      # глаз у самой реки: плавать хватит, дальше обходить
            x,y,z,h,_=p; c=cell(x,y); last=(x,y)
            if c!=cell(*mark[:2]) : seen[c]=seen.get(c,0)+1
            if to and math.hypot(x-to[0],y-to[1])<to[2]: return 0
            if math.hypot(x-far[0],y-far[1])>8: far=(x,y,io.now())
            elif run and io.now()-far[2]>15:      # топчется: слезть и уйти шагом наугад
                io.drop(); io.go(False); io.soft(True); goal=rnd.uniform(-math.pi,math.pi); plan=calm=io.now()+7; far=(x,y,io.now()); mark=(x,y,io.now(),z); io.go(True)
            if calm and io.now()>calm: calm=0; io.go(False); io.soft(False); io.go(True)
            if math.dist((x,y,z),(mark[0],mark[1],mark[3]))>.8: mark=(x,y,io.now(),z)
            elif io.now()-mark[2]>1.6:      # стоит на месте: впереди стена
                q=next((q for r in (1.5,3,4.5,6) if (q:=cell(x+r*math.cos(h),y+r*math.sin(h)))!=c and q not in bad),None)
                if q and not run: bad[q]='стена'
                hit=hit+1 if io.now()-thit<8 else 1; thit=io.now(); goal=choose(x,y,h+math.pi,seen,bad,rnd,step) if hit<3 else rnd.uniform(-math.pi,math.pi); plan=io.now()+hold; mark=(x,y,io.now()+.6,z); hit%3 or io.drop()      # в углу выбор может снова вести в стену: тогда наугад
            if io.now()>plan: goal=math.atan2(to[1]-y,to[0]-x) if to else choose(x,y,h,seen,bad,rnd,step); plan=io.now()+(2 if to else hold)
            d=turn(h,goal)
            if abs(d)>.08: io.yaw(max(-.9,min(.9,d)))
            g=math.hypot(x-shot[0],y-shot[1])
            if not to and (g>14 or g>4 and io.now()-ts>20): shot=(x,y); ts=io.now(); io.shot('')
        return 0
    finally: io.go(False)

class Game:
    def __init__(s,name):
        sys.path.insert(0,L+'/gfx'); import fcntl,struct
        s.name=name; s.n=0; s.st=struct; s.fc=fcntl; f=s.f=os.open('/dev/uinput',os.O_WRONLY|os.O_NONBLOCK)
        for t in (1,2): fcntl.ioctl(f,0x40045564,t)
        for k in (17,42,57,272,273): fcntl.ioctl(f,0x40045565,k)
        for r in (0,1): fcntl.ioctl(f,0x40045566,r)
        os.write(f,struct.pack('80sHHHHi',b'acb-walk',3,1,1,1,0)+b'\0'*1024); fcntl.ioctl(f,0x5501); time.sleep(.8)
        s.env=dict(os.environ,DISPLAY=':0'); s.log=open(G,'rb'); s.log.seek(0,2); s.p=None; s.tp=0; s.grass=1; s.zero=0; s.fault=0; s.K=None; s.up=0; s.csv=open(f'{L}/walk-{name}.tsv','a')
    def ev(s,*e):
        for t,c,v in e: os.write(s.f,s.st.pack('llHHi',0,0,t,c,v))
        os.write(s.f,s.st.pack('llHHi',0,0,0,0,0))
    now=staticmethod(time.time); sleep=staticmethod(time.sleep)
    def read(s):
        for l in s.log.read().decode(errors='replace').splitlines():
            m=re.search(r'ГДЕ (-?\d+) (-?\d+) (-?\d+) (-?\d+) (-?\d+) (-?\d+)',l)
            if m: a=[int(q) for q in m.groups()]; s.p=(a[0]/100,a[1]/100,a[2]/100,math.atan2(a[4],a[3]),a[5]/100); s.tp=time.time()
            m=re.search(r'травинок (\d+) в кадре',l)
            if m: s.zero=0 if int(m[1]) else s.zero+1; s.grass=int(m[1])
            s.fault+='FAULT' in l
    def pos(s): s.read(); return s.p if s.p and time.time()-s.tp<2 else None
    def inside(s): return s.zero>=4
    def alive(s): return subprocess.run(['pgrep','-x','ACBSP.exe'],stdout=subprocess.DEVNULL).returncode==0
    def x(s,*a): return subprocess.run(['xprop',*a],env=s.env,capture_output=True,text=True).stdout
    def focus(s): return 'Assassin' in s.x('-id',s.x('-root','_NET_ACTIVE_WINDOW').split()[-1],'WM_NAME')
    calm=False
    def soft(s,on): s.calm=on
    def go(s,on): s.ev(*[(1,k,int(on)) for k in ((17,273,57) if RUN and not(on and s.calm) else (17,))])
    def drop(s): s.go(False); s.ev((1,42,1)); time.sleep(.25); s.ev((1,42,0)); time.sleep(1.2); s.go(True)      # висит или сидит на стене: отпустить
    def mouse(s,dx,dy):
        k=max(1,int(max(abs(dx),abs(dy))//24)); px=py=0
        for i in range(1,k+1): nx,ny=dx*i//k,dy*i//k; s.ev((2,0,nx-px),(2,1,ny-py)); px,py=nx,ny; time.sleep(.004)
    def tune(s):
        """Сколько точек мыши на радиан и в какую сторону: повернуть и посмотреть."""
        time.sleep(1); a=s.pos(); s.mouse(400,0); time.sleep(1); b=s.pos(); d=turn(a[3],b[3]); s.K=400/d if .93<abs(d)<1.21 else -376; abs(d)>.05 or s.drop(); print('точек на радиан %.0f'%s.K)
    def yaw(s,d): s.mouse(int(d*s.K),0)
    def grab(s,note):
        w=s.x('-root','_NET_ACTIVE_WINDOW').split()[-1]; o=f'{L}/shots/{s.name}_{s.n:03d}.jpg'; subprocess.run(['import','-window',w,'-quality','93',o],env=s.env,timeout=15)
        rss=next((int(l.split()[1])//1024 for l in open('/proc/%s/status'%subprocess.run(['pgrep','-x','ACBSP.exe'],capture_output=True,text=True).stdout.split()[0]) if l.startswith('VmRSS')),0)
        print(s.n,time.strftime('%T'),*('%.1f'%q for q in (s.p or (0,)*5)),rss,s.grass,s.fault,note,sep='\t',file=s.csv,flush=True); s.n+=1
    def shot(s,note):
        s.grab(note)
        if note or s.n%4: return
        s.go(False); time.sleep(.4); s.mouse(0,-130); time.sleep(.5); s.grab('вверх'); s.mouse(0,430); time.sleep(.5); s.grab('вниз'); s.mouse(0,-300); s.go(True)      # раз в четыре кадра: крыши и земля под ногами

class Town:
    """Нарисованный город для проверки: дома 14x14 через 20 м, вокруг стена, в одной клетке «задание»."""
    def __init__(s,door=None): s.t=0; s.a=[3.,3.,0.]; s.on=0; s.door=door; s.shots=0; s.gone=0
    def now(s): return s.t
    def wall(s,x,y): return not(0<x<117 and 0<y<117) or (x%20>6 and y%20>6)
    def sleep(s,d):
        s.t+=d
        if s.on:
            nx,ny=s.a[0]+4*d*math.cos(s.a[2]),s.a[1]+4*d*math.sin(s.a[2])
            if not s.wall(nx,ny): s.a[:2]=nx,ny
        if s.door and math.hypot(s.a[0]-s.door[0],s.a[1]-s.door[1])<3: s.gone=1
    def pos(s): return None if s.gone else (*s.a[:2],0,s.a[2],12)
    def inside(s): return 0
    def alive(s): return 1
    def focus(s): return 1
    def go(s,on): s.on=on
    def yaw(s,d): s.a[2]+=d
    def drop(s): pass
    def soft(s,on): pass
    def shot(s,n): s.shots+=1

if __name__=='__main__':
    if sys.argv[1]=='test':
        for seed in range(5):
            t=Town(); seen,bad={},{}; assert walk(t,30,seen,bad,random.Random(seed))==0; free=sum(not t.wall(4*i+2,4*j+2) for i in range(29) for j in range(29)); assert len(seen)>.45*free,(seed,len(seen),free); assert t.shots>60
        t=Town(); assert walk(t,10,{},{},random.Random(3),False,(43,43,4))==0 and math.hypot(t.a[0]-43,t.a[1]-43)<4.5
        t=Town(); assert walk(t,30,{},{},random.Random(4),True)==0
        t=Town((43,3)); seen,bad={},{}; r=walk(t,30,seen,bad,random.Random(1)); assert r==3 and 'вход' in bad.values(); print('ok: обходит дома, пройдено %d из %d клеток, вход запоминает'%(len(seen),free)); sys.exit()
    import signal; signal.signal(15,lambda *_:sys.exit(9))      # остановили снаружи: карту сохранить
    F=L+'/walk.json'; d=json.load(open(F)) if os.path.exists(F) else dict(seen=[],bad=[]); seen={tuple(k):v for k,v in d['seen']}; bad={tuple(k):v for k,v in d['bad']}
    if sys.argv[1]=='goto':      # walk.py goto ИМЯ X Y [РАДИУС [КУРС°]] : прийти в точку, повернуться, снять
        g=Game(sys.argv[2]); g.tune(); X,Y,*q=map(float,sys.argv[3:]); r=walk(g,3,{},{},random.Random(),RUN,(X,Y,q[0] if q else 3)); time.sleep(1.2)
        if len(q)>1: [(g.yaw(turn(g.pos()[3],math.radians(q[1]))),time.sleep(.5)) for _ in range(3)]
        time.sleep(1); g.grab('точка'); print('goto',r,g.pos()); sys.exit(r)
    g=Game(sys.argv[2]); g.tune(); r=9
    try: r=walk(g,float(sys.argv[1]),seen,bad,random.Random(),RUN)
    finally: json.dump(dict(seen=[[list(k),v] for k,v in seen.items()],bad=[[list(k),v] for k,v in bad.items()]),open(F,'w')); print('выход',r,'кадров',g.n,'клеток',len(seen),'FAULT',g.fault)
    sys.exit(r)

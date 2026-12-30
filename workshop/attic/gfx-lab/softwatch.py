"""softwatch.py [минут] — ловит сцены с грубой тенью: где мягкая не построилась (softmap.h) или игра сбросила b15 («видеокарта сама сглаживает тень», без него шейдер режет её до да/нет, край идёт квадратами). Пишет, чем кадр отличался. НЕ запускать, пока игрок играет: 27.12 23:15:51 игра упала во время обхода памяти (совпадение или причина, не доказано). Только читает память игры; карта адресов: gfx/out/МОДУЛЬ.map (lld-link /map из того же .obj)."""
import re,struct,subprocess as sp,sys,time,os
sys.path[:1]=[]      # в папке gfx свой dis.py
G=(os.environ.get('ACB_GAME') or os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))+'/'; mod=open(G+'gfx_auto.txt').read().strip()[:-4]; os.nice(15); os.sched_setaffinity(0,{13,14,15})
if '--обход' not in sys.argv: sys.exit('обходит память игры: только на своём запуске, с ключом --обход')
pid=sp.check_output(['pgrep','-x','ACBSP.exe']).split()[0].decode(); base=min(int(l.split('-')[0],16) for l in open(f'/proc/{pid}/maps') if mod+'.dll' in l)
sym={}
for l in open(f'gfx/out/{mod}.map'):
    m=re.match(r'\s*[0-9a-f]{4}:[0-9a-f]{8}\s+_?(\S+)\s+([0-9a-f]{16})',l)
    if m: sym[m[1]]=int(m[2],16)-0x10000000
F=open(f'/proc/{pid}/mem','rb',0)
def rd(n,f='i'):
    F.seek(base+sym[n if n in sym else n+'.0']); v=struct.unpack('<'+f,F.read(struct.calcsize('<'+f))); return v[0] if len(f)==1 else ['%.4f'%x for x in v]
def state(): return {n:rd(n) for n in ('frameNo','smBad','smF','smTry','smTryF','hzF','aoF','aoDone','cmF','aoW','aoH','nsu','nsh_')}|{n:rd(n,f) for n,f in (('hzP','4f'),('aoP','4f'),('aoT','2f'),('cmE','3f'))}
def contexts():      # контексты отрисовки игры: +0xc устройство, +0x1010 числа, +0x2050 b0..b15
    F.seek(base+sym['aoR']); a=struct.unpack('<I',F.read(4))[0]; F.seek(a+4); pat=F.read(4); r=[]
    for l in open(f'/proc/{pid}/maps'):
        q,p=l.split()[:2]; lo,hi=(int(x,16) for x in q.split('-'))
        if p!='rw-p' or len(l.split())>5 or hi-lo>0x10000000 or lo>0x40000000: continue      # память видеокарты и файлов не трогать
        try: F.seek(lo); b=F.read(hi-lo)
        except OSError: continue
        i=b.find(pat)
        while i>=0:
            o=i-0xc
            if not i&3 and o>=0 and o+0x2a4c<=len(b):
                z=struct.unpack('<16I',b[o+0x2050:o+0x2090])
                if z[15]==1 and max(z)==1 and sum(1 for x in struct.unpack('<896f',b[o+0x1010:o+0x1e10]) if x==x and 1e-6<abs(x)<1e6)>200: r.append(lo+o)
            i=b.find(pat,i+4)
    return r
C=contexts(); print('контекстов отрисовки',len(C),flush=True); bz=0; bt=0
def b15():
    v=[]
    for o in C: F.seek(o+0x208c); v.append(struct.unpack('<I',F.read(4))[0])
    return v
def shadow():      # c64, c65 — края клетки карты теней, c77 — радиус: что игра держит в каждом контексте
    r=[]
    for o in C:
        v=[]
        for c in (64,65,77,82): F.seek(o+0x1010+16*c); v+=[tuple(round(x,5) for x in struct.unpack('<4f',F.read(16)))]
        r.append(v)
    return r
for v in sorted(set(map(str,shadow()))): print('  c64 c65 c77 c82',v,flush=True)
end=time.time()+60*float(sys.argv[1]); off=0; shot=0; good=0; bad=0; last=rd('frameNo')
while time.time()<end:
    z=[0]*len(C)
    try:
        for _ in range(12): z=[x+(y==0) for x,y in zip(z,b15())]; time.sleep(.02)
        s=state()
    except OSError: print('игра закрыта'); break
    if s['frameNo']==last: continue
    last=s['frameNo']; d=last-s['smF']; w=max(z,default=0)
    try: N=sum(1 for v in shadow() if v[1][0]==0 or v[2][0]==0)
    except OSError: break
    if N and s['aoF']>=last-3 and time.time()-bt>8: bt=time.time(); print(time.strftime('%T'),'НУЛИ в числах тени, контекстов',N,shadow()[0],'b15',b15(),'мягкая',d<=3,sp.run(['bash','gfx/peek.sh','1','0'],capture_output=True,text=True).stdout.split('\n')[0],flush=True)
    if w>=4 and s['aoF']>=last-3:
        bz+=1
        if time.time()-bt>8: bt=time.time(); print(time.strftime('%T'),'b15 СБРОШЕН, раз из 12 по контекстам',z,'мягкая',d<=3,sp.run(['bash','gfx/peek.sh','1','0'],capture_output=True,text=True).stdout.split('\n')[0],flush=True)
    if d<=3:
        good+=1
        if off: print(time.strftime('%T'),'снова мягкая, без неё %.1f с'%(time.time()-off),flush=True)
        off=0; continue
    bad+=1
    if not off: off=time.time(); print(time.strftime('%T'),'НЕТ мягкой',s,flush=True)
    if time.time()-off>1 and time.time()-shot>12 and s['aoF']>=last-3: shot=time.time(); print(time.strftime('%T'),'кадр',s,sp.run(['bash','gfx/peek.sh','1','0'],capture_output=True,text=True).stdout.split('\n')[0],flush=True)
print('с мягкой %d, без неё %d, со сброшенным b15 %d'%(good,bad,bz))

"""pad.py действия... — подаёт команды в виртуальный геймпад Steam. st:X:Y:сек — стик (Y вверх = 1); jump:X:Y:сек — RT, затем стик, затем A; btn:A|B:сек; cam:X:Y:сек — камера; wait:сек. Останавливается, если игра не в фокусе."""
import os,re,struct,sys,time,glob,subprocess
if os.environ.get('KBD') or 'X-Box 360 pad' not in open('/proc/bus/input/devices').read():   # геймпад спит: то же самое клавиатурой и мышью
    import fcntl; f=os.open("/dev/uinput",os.O_WRONLY|os.O_NONBLOCK); K=dict(W=17,A=30,S=31,D=32,SPACE=57,E=18,SHIFT=42)
    for t in (1,2): fcntl.ioctl(f,0x40045564,t)
    for k in [*K.values(),272,273]: fcntl.ioctl(f,0x40045565,k)
    for r in (0,1): fcntl.ioctl(f,0x40045566,r)
    os.write(f,struct.pack("80sHHHHi",b"acb-test-kbd",3,0x1,0x1,1,0)+b"\0"*(4*64*4)); fcntl.ioctl(f,0x5501); time.sleep(.6); E=dict(os.environ,DISPLAY=":0",XAUTHORITY=os.environ["XAUTHORITY"]); X=lambda *a: subprocess.run(["xprop",*a],env=E,capture_output=True,text=True).stdout
    def ev(*e):
        for t,c,v in e: os.write(f,struct.pack("llHHi",0,0,t,c,v))
        os.write(f,struct.pack("llHHi",0,0,0,0,0))
    CAM=float(os.environ.get('CAMK','1500'))
    try:
        for a in sys.argv[1:]:
            p=a.split(':')
            if p[0]=='wait': time.sleep(float(p[1])); continue
            if "Assassin" not in X("-id",X("-root","_NET_ACTIVE_WINDOW").split()[-1],"WM_NAME"): print('игра не в фокусе, стоп перед',a); break
            if p[0]=='cam':
                x,y,t=map(float,p[1:4]); t0=time.time(); gx=gy=0
                while (q:=time.time()-t0)<t: nx,ny=int(x*CAM*q),int(-y*CAM*q); ev((2,0,nx-gx),(2,1,ny-gy)); gx,gy=nx,ny; time.sleep(.008)
            elif p[0]=='st':
                x,y,t=map(float,p[1:4]); ks=[K[n] for n,o in (('W',y>.35),('S',y<-.35),('D',x>.35),('A',x<-.35)) if o]; [ev((1,k,1)) for k in ks]; time.sleep(t); [ev((1,k,0)) for k in ks]
            elif p[0]=='btn': c={'A':57,'B':42,'X':272,'Y':18}[p[1]]; ev((1,c,1)); time.sleep(float(p[2])); ev((1,c,0))
    finally: ev(*[(1,k,0) for k in [*K.values(),272,273]]); fcntl.ioctl(f,0x5502)
    sys.exit()
D=open('/proc/bus/input/devices').read().split('\n\n'); ev=next(re.search(r'event\d+',l)[0] for l in D if 'X-Box 360 pad' in l); f=os.open('/dev/input/'+ev,os.O_WRONLY)
E=dict(os.environ,DISPLAY=":0",XAUTHORITY=os.environ["XAUTHORITY"]); X=lambda *a: subprocess.run(["xprop",*a],env=E,capture_output=True,text=True).stdout
foc=lambda: "Assassin" in X("-id",X("-root","_NET_ACTIVE_WINDOW").split()[-1],"WM_NAME")
def w(*e):
    for t,c,v in e: os.write(f,struct.pack('llHHi',0,0,t,c,v))
    os.write(f,struct.pack('llHHi',0,0,0,0,0))
s=lambda x,y:((3,0,int(x*32767)),(3,1,int(-y*32767)))
try:
    for a in sys.argv[1:]:
        p=a.split(':')
        if p[0]=='wait': time.sleep(float(p[1])); continue
        if not foc(): print('игра не в фокусе, стоп перед',a); break
        if p[0]=='st': w(*s(float(p[1]),float(p[2]))); time.sleep(float(p[3])); w(*s(0,0))
        elif p[0]=='cam': w((3,3,int(float(p[1])*32767)),(3,4,int(-float(p[2])*32767))); time.sleep(float(p[3])); w((3,3,0),(3,4,0))
        elif p[0]=='jump': w((3,5,255)); time.sleep(.12); w(*s(float(p[1]),float(p[2]))); time.sleep(.1); w((1,304,1)); time.sleep(float(p[3])); w((1,304,0)); time.sleep(.1); w(*s(0,0),(3,5,0))
        elif p[0]=='btn': c={'A':304,'B':305,'X':307,'Y':308}[p[1]]; w((1,c,1)); time.sleep(float(p[2])); w((1,c,0))
finally: w((3,0,0),(3,1,0),(3,3,0),(3,4,0),(3,5,0),(1,304,0),(1,305,0),(1,307,0),(1,308,0))

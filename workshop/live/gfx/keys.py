"""keys.py [key:NAME[:сек] | mouse:dx:dy | wait:сек]... — виртуальные клавиатура и мышь через uinput"""
import os,struct,fcntl,time,sys
C=dict(PGUP=104,PGDN=109,BACKSPACE=14,F1=59,F3=61,LCTRL=29,ESC=1,ENTER=28,SPACE=57,W=17,A=30,S=31,D=32,UP=103,DOWN=108,LEFT=105,RIGHT=106,N1=2,N2=3,N3=4,N4=5,TAB=15,E=18,SHIFT=42,RMB=273,LMB=272)
f=os.open("/dev/uinput",os.O_WRONLY|os.O_NONBLOCK)
for t in(1,2): fcntl.ioctl(f,0x40045564,t)
for k in C.values(): fcntl.ioctl(f,0x40045565,k)
for r in(0,1): fcntl.ioctl(f,0x40045566,r)
os.write(f,struct.pack("80sHHHHi",b"acb-test-kbd",3,0x1,0x1,1,0)+b"\0"*(4*64*4)); fcntl.ioctl(f,0x5501); time.sleep(.8)
def ev(t,c,v): os.write(f,struct.pack("llHHi",0,0,t,c,v))
import subprocess,glob
E=dict(os.environ,DISPLAY=":0",XAUTHORITY=os.environ["XAUTHORITY"]); X=lambda *a: subprocess.run(["xprop",*a],env=E,capture_output=True,text=True).stdout
def focused():
    w=X("-root","_NET_ACTIVE_WINDOW").split()[-1]; return "Assassin" in X("-id",w,"WM_NAME")
for a in sys.argv[1:]:
    if not a.startswith("wait") and not focused(): print("игра не в фокусе, стоп перед",a); break
    p=a.split(":")
    if p[0]=="wait": time.sleep(float(p[1]))
    elif p[0]=="combo":      # combo:W+RMB+SPACE:сек — держать вместе
        ks=[C[x] for x in p[1].split("+")]
        for k in ks: ev(1,k,1); ev(0,0,0); time.sleep(.06)
        time.sleep(float(p[2]))
        for k in ks[::-1]: ev(1,k,0); ev(0,0,0)
    elif p[0]=="mouse":
        for _ in range(40): ev(2,0,int(p[1])//40); ev(2,1,int(p[2])//40); ev(0,0,0); time.sleep(.012)
    else: ev(1,C[p[1]],1); ev(0,0,0); time.sleep(float(p[2]) if len(p)>2 else .12); ev(1,C[p[1]],0); ev(0,0,0); time.sleep(.25)
fcntl.ioctl(f,0x5502)

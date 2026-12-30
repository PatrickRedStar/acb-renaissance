"""xclick.py "Имя окна" x y — поднять X-окно и послать щелчок в точку окна (XSendEvent)."""
import ctypes as C,os,glob,subprocess,sys,time
os.environ.update(DISPLAY=":0",XAUTHORITY=os.environ["XAUTHORITY"])
P=lambda *a: subprocess.run(["xprop",*a],capture_output=True,text=True).stdout
X=C.CDLL("libX11.so.6"); T=C.CDLL("libXtst.so.6"); X.XOpenDisplay.restype=C.c_void_p; X.XDefaultRootWindow.restype=C.c_ulong; X.XInternAtom.restype=C.c_ulong
d=C.c_void_p(X.XOpenDisplay(None)); root=X.XDefaultRootWindow(d); name,x,y=sys.argv[1],int(sys.argv[2]),int(sys.argv[3])
w=next(int(i.strip(" ,"),16) for i in P("-root","_NET_CLIENT_LIST").split("#")[1].split(",") if P("-id",i.strip(),"WM_NAME").rstrip().endswith('"%s"'%name))
class CM(C.Structure): _fields_=[("type",C.c_int),("serial",C.c_ulong),("send",C.c_int),("d",C.c_void_p),("w",C.c_ulong),("mt",C.c_ulong),("fmt",C.c_int),("l",C.c_long*5),("pad",C.c_long*12)]
e=CM(33,0,1,d,w,X.XInternAtom(d,b"_NET_ACTIVE_WINDOW",0),32,(C.c_long*5)(2,0,0,0,0)); X.XSendEvent(d,C.c_ulong(root),0,C.c_long(0x180000),C.byref(e)); X.XSync(d,0); time.sleep(.6)
print("активно",P("-root","_NET_ACTIVE_WINDOW").split()[-1],"нужно",hex(w))
X.XWarpPointer(d,C.c_ulong(0),C.c_ulong(w),0,0,0,0,x,y); X.XSync(d,0); time.sleep(.3)
class BE(C.Structure): _fields_=[("type",C.c_int),("serial",C.c_ulong),("send",C.c_int),("d",C.c_void_p),("w",C.c_ulong),("root",C.c_ulong),("sub",C.c_ulong),("t",C.c_ulong),("x",C.c_int),("y",C.c_int),("xr",C.c_int),("yr",C.c_int),("state",C.c_uint),("b",C.c_uint),("ss",C.c_int),("pad",C.c_long*12)]
for ty,m,st in((6,64,0),(4,4,0),(5,8,256)):
    b=BE(ty,0,1,d,w,root,0,0,x,y,x,y,st,0 if ty==6 else 1,1); X.XSendEvent(d,C.c_ulong(w),1,C.c_long(m),C.byref(b)); X.XSync(d,0); time.sleep(.12)

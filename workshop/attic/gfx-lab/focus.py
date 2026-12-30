"""focus.py — вывести окно игры вперёд (только когда игрок разрешил)"""
import os,glob,subprocess,re,ctypes as C
os.environ.update(DISPLAY=":0",XAUTHORITY=glob.glob("/run/user/1000/.mutter-Xwaylandauth*")[0]); X=lambda *a: subprocess.run(["xprop",*a],capture_output=True,text=True).stdout
ids=re.findall(r'0x[0-9a-f]+',X("-root","_NET_CLIENT_LIST")); g=[i for i in ids if "Assassin" in X("-id",i,"WM_NAME")]; print("окна",g)
if g:
    x=C.CDLL("libX11.so.6"); x.XOpenDisplay.restype=C.c_void_p; d=C.c_void_p(x.XOpenDisplay(None)); x.XDefaultRootWindow.restype=C.c_ulong; r=x.XDefaultRootWindow(d); x.XInternAtom.restype=C.c_ulong
    class M(C.Structure): _fields_=[("type",C.c_int),("serial",C.c_ulong),("send",C.c_int),("d",C.c_void_p),("w",C.c_ulong),("mt",C.c_ulong),("fmt",C.c_int),("l",C.c_long*5),("pad",C.c_long*12)]
    n=int(X("-id",g[0],"_NET_WM_DESKTOP").split()[-1]); m=M(33,0,1,d,r,x.XInternAtom(d,b"_NET_CURRENT_DESKTOP",0),32,(C.c_long*5)(n,0,0,0,0)); x.XSendEvent(d,C.c_ulong(r),0,C.c_long(0x180000),C.byref(m)); x.XFlush(d); x.XSync(d,0)
    import time; time.sleep(1); print(X("-id",X("-root","_NET_ACTIVE_WINDOW").split()[-1],"WM_NAME").strip())

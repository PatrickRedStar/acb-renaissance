"""focus.py [сек] : вывести окно игры вперёд. Если за ПК кто-то есть (ввод был меньше сек назад, по умолчанию 120), фокус не трогает. 0 - игра активна, 1 - нет окна, 2 - человек за ПК"""
import ctypes as C,os,re,subprocess,sys,time
E=dict(os.environ,DISPLAY=':0'); x=lambda *a: subprocess.run(['xprop',*a],env=E,capture_output=True,text=True).stdout
act=lambda: 'Assassin' in x('-id',x('-root','_NET_ACTIVE_WINDOW').split()[-1],'WM_NAME')
if act(): sys.exit(0)
w=next((q for q in re.findall('0x[0-9a-f]+',x('-root','_NET_CLIENT_LIST')) if 'Assassin' in x('-id',q,'WM_NAME')),None)
if not w: print('нет окна игры'); sys.exit(1)
idle=int(re.findall(r'\d+',subprocess.run('gdbus call --session --dest org.gnome.Mutter.IdleMonitor --object-path /org/gnome/Mutter/IdleMonitor/Core --method org.gnome.Mutter.IdleMonitor.GetIdletime'.split(),capture_output=True,text=True).stdout)[-1])/1000
if idle<float(sys.argv[1] if len(sys.argv)>1 else 120): print('за ПК человек (ввод %d с назад), фокус не беру'%idle); sys.exit(2)
class M(C.Structure): _fields_=[('type',C.c_int),('serial',C.c_ulong),('send',C.c_int),('d',C.c_void_p),('w',C.c_ulong),('mt',C.c_ulong),('fmt',C.c_int),('l',C.c_long*5),('pad',C.c_long*16)]
X=C.CDLL('libX11.so.6'); X.XOpenDisplay.restype=C.c_void_p; X.XDefaultRootWindow.restype=X.XInternAtom.restype=C.c_ulong; d=C.c_void_p(X.XOpenDisplay(b':0')); r=X.XDefaultRootWindow(d)
m=M(33,0,1,d,int(w,16),X.XInternAtom(d,b'_NET_ACTIVE_WINDOW',0),32,(C.c_long*5)(2,0,0,0,0)); X.XSendEvent(d,C.c_ulong(r),0,C.c_long(0x180000),C.byref(m)); X.XFlush(d)
for _ in range(20):
    time.sleep(.15)
    if act(): print('окно игры выведено вперёд'); sys.exit(0)
print('окно не стало активным'); sys.exit(1)

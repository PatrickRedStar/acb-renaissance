"""xwins.py: список всех окон X, даже скрытых (только чтение): номер, имя, размер, виден ли"""
import ctypes as C
X=C.CDLL('libX11.so.6'); X.XOpenDisplay.restype=C.c_void_p; d=C.c_void_p(X.XOpenDisplay(None)); X.XDefaultRootWindow.restype=C.c_ulong
class A(C.Structure): _fields_=[('x',C.c_int),('y',C.c_int),('w',C.c_int),('h',C.c_int),('b',C.c_int),('dep',C.c_int),('v',C.c_void_p),('root',C.c_ulong),('cls',C.c_int),('bg',C.c_int),('wg',C.c_int),('bs',C.c_int),('bp',C.c_ulong),('bx',C.c_ulong),('su',C.c_int),('cm',C.c_ulong),('mi',C.c_int),('state',C.c_int),('m1',C.c_long),('m2',C.c_long),('m3',C.c_long),('ovr',C.c_int),('scr',C.c_void_p)]
E=C.CFUNCTYPE(C.c_int,C.c_void_p,C.c_void_p)(lambda *a:0); X.XSetErrorHandler(E)
def walk(w,l):
    r,p,ch,n=C.c_ulong(),C.c_ulong(),C.POINTER(C.c_ulong)(),C.c_uint()
    if not X.XQueryTree(d,C.c_ulong(w),C.byref(r),C.byref(p),C.byref(ch),C.byref(n)): return
    for i in range(n.value):
        c=ch[i]; nm=C.c_char_p(); X.XFetchName(d,C.c_ulong(c),C.byref(nm)); a=A(); X.XGetWindowAttributes(d,C.c_ulong(c),C.byref(a))
        if nm.value or (a.w>200 and a.h>100 and a.state==2): print(hex(c),(nm.value or b'-').decode(errors='replace')[:60],a.w,a.h,'виден' if a.state==2 else 'скрыт')
        if l<2: walk(c,l+1)
walk(X.XDefaultRootWindow(d),0)

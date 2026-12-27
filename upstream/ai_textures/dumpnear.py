"""dumpnear.py ФАЙЛ X Y РАДИУС — рисования кадра из gfx_dump, чей предмет стоит рядом с точкой (метры). Место предмета: c8..c10, столбец w."""
import sys,re,struct,math
f,X,Y,R=sys.argv[1],*map(float,sys.argv[2:5]); c={}; bl='?'
for n,l in enumerate(open(f,errors='ignore'),1):
    if l.startswith('vsc c'):
        p=l.split(); c[int(p[1][1:])]=struct.unpack('>4f',bytes.fromhex(''.join(p[2:6])))
    elif l.startswith('draw') and all(i in c for i in(8,9,10)):
        x,y,z=(c[i][3] for i in(8,9,10)); d=math.hypot(x-X,y-Y)
        if d<R: s=math.sqrt(sum(c[i][0]**2 for i in(8,9,10))); print('%5d %.1f м, место %.1f %.1f %.2f, масштаб %.2f: %s'%(n,d,x,y,z,s,re.sub(r' s[6-9a-f]:\S+','',l.strip())[:170]))

"""sheet.py OUT DIR KEY[,x,y]...: было | стало | оригинал Ubisoft (простое увеличение), два ряда: 1:1 (450 точек) и x2 (225 точек) -> sheets/"""
import sys;from lib import *
def ubi(k,h,w):
    p=D/'src'/f'u_{k}.npy'
    if not p.exists():return
    u=np.load(p)[...,:3];s=w//u.shape[1];return (u,s)
def row(k,x,y,new,S,Y):
    d=ImageDraw.Draw(S);a=lev(D/'src'/f'{k}.tex');b=lev(new/f'{k}.tex');h,w=a.shape[:2];u=ubi(k,h,w)
    for r,c in enumerate((450,225)):
        for j,q in enumerate((a,b)):S.paste(crop(q,x,y,c).resize((450,450),0),(r*1365+j*455,Y+14))
        if u:q,s=u;S.paste(crop(q,x//s,y//s,c//s+1).resize(((c//s+1)*s*450//c,)*2,3).crop((0,0,450,450)),(r*1365+910,Y+14))
        for j,t in enumerate(('было','стало','Ubisoft')):d.text((r*1365+j*455,Y+1),f'{k} {nm(k)} {("was","now","Ubisoft")[j]} {"1:1" if not r else "x2"}',fill='yellow')
if __name__=='__main__':
    out,new,*ks=sys.argv[1:];S=Image.new('RGB',(2730,len(ks)*468))
    for i,s in enumerate(ks):
        k,*r=s.split(',');h,w=lev(D/'src'/f'{k}.tex').shape[:2];x,y=map(int,r) if r else (int(w*.4),int(h*.4));row(k,x,y,Path(new),S,i*468)
    S.save(out,quality=92)

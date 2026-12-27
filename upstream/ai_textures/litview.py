"""litview.py ВЫХОД.jpg кадр x0,y0,x1,y1 [кадр x0,y0,x1,y1 ...] — светлые места готового кадра: снимает таблицу игры и свой скат на камне, кладёт новые. Слева как в кадре, справа новое.
Поканально и без свечения: годится, чтобы выбрать числа, не чтобы мерить. env A — где начинается скат камня, M=0 — камень не трогать"""
import sys,os,numpy as np; from PIL import Image
T=np.array([0,3,20,38,59,81,106,133,161,187,211,233,252,255,255,255])/255.; X=np.linspace(0,1,4001); lut=lambda c:np.interp(c*15,np.arange(16),T); sm=lambda a,b,x:np.clip((x-a)/(b-a),0,1)**2*(3-2*np.clip((x-a)/(b-a),0,1))
old=lambda c:c+.5*(lut(c)-c); new=lambda c,m:c+.5*(1-sm(.55,.95,m))*(lut(c)-c)
lit0=lambda D,a=.60:np.where(D<a,D,a+(1-a)*(1-np.exp(-np.maximum(D-a,0)/(1-a)))); inv0=lambda v,a=.60:np.where(v<a,v,a-(1-a)*np.log(np.maximum(1-(v-a)/(1-a),.012)))
def lit1(D,a): t=np.maximum(D-a,0)/(1-a); return np.where(D<a,D,a+(1-a)*t/(1+t))
def after(p,A,stone=True):
    c=np.interp(p,old(X),X); 
    if stone: D=np.maximum(inv0(c),1e-4); M=D.max(-1,keepdims=True); c=.5*D*lit1(M,A)/M+.5*lit1(D,A)      # как в gfx/lit.h: наполовину по самому яркому каналу
    m=c@np.array([.2126,.7152,.0722]); return np.clip(new(c,m[...,None]),0,1)
if __name__=='__main__':
    A=float(os.environ.get('A','.5')); st=os.environ.get('M','1')=='1'; R=[]
    for f,b in zip(sys.argv[2::2],sys.argv[3::2]):
        p=np.asarray(Image.open(f).convert('RGB').crop([int(x) for x in b.split(',')])).astype(np.float32)/255; q=after(p,A,st); R.append(np.concatenate([p,q],1)); w=lambda a:(a.min(-1)>=245/255).mean()*100
        print(os.path.basename(f),b,'белого %.1f%% -> %.1f%%'%(w(p),w(q)),'медиана',np.median(p.reshape(-1,3),0).round(2),'->',np.median(q.reshape(-1,3),0).round(2),'разброс в светлом %.3f -> %.3f'%(p[p.mean(-1)>.75].std(),q[p.mean(-1)>.75].std()))
    W=max(r.shape[1] for r in R); o=np.concatenate([np.pad(r,((0,8),(0,W-r.shape[1]),(0,0))) for r in R],0); Image.fromarray((o*255+.5).astype(np.uint8)).save(sys.argv[1],quality=93)

"""Corner shadow measured in the running game: the same view in build 10 and build 11, tone and detail band undone. Then the new strength on it."""
from sim import *
B11=load(D/'b11_apply.py').programs(AO,'GrPs')[1]
def undo_with(code,a,d):
    z=a.copy();m=mean(a)
    for i in range(14):z=np.clip(z+a-sh(code,z,.65,m,d),0,1);m=mean(z)
    return band(z,-.195),m
def med(x):
    from PIL import Image,ImageFilter
    return np.asarray(Image.fromarray((np.clip(x,0,1)*255).astype('uint8')).filter(ImageFilter.MedianFilter(5)),'f4')/255
def corner(W=1280):
    a,b=(img(T/'live/shots'/f,W) for f in('build10_a0.png','build11_a0.png'));d=np.where(sky(a),3000,12).astype('f4');za,_=undo_with(PREV,a,d);zb,m=undo_with(B11,b,d)
    L=lambda x:x@np.array([.3,.59,.11],'f4');r=med(np.clip(L(zb)/np.maximum(L(za),.02),0,1));l=L(za);su=np.clip((l-.42)*2.1,0,1);o=np.clip((1-r)/(1-.4*l),0,1);t=np.clip(o/(.82*(1-.45*su)),0,.97);return a,b,za,zb,t,su,d,m
def redo(za,t,su,k=1.9):
    o=(1-(1-t)**k)*.9*(1-.35*su);return za*(1-o+.4*o*(za@np.array([.3,.59,.11],'f4')))[...,None]
if __name__=='__main__':
    a,b,za,zb,t,su,d,m=corner();n=redo(za,t,su,float(sys.argv[1]) if len(sys.argv)>1 else 1.9);NEW_=np.clip(sh(NEW,band(n,.065,.65),.65,mean(n),d),0,1)
    from PIL import Image
    S=lambda x:Image.fromarray((np.clip(x,0,1)*255+.5).astype('uint8'));o=Image.new('RGB',(2570,1450))
    for i,x in enumerate((a,b,NEW_,np.repeat((1-t)[...,None],3,-1))):o.paste(S(x),(i%2*1290,i//2*730))
    o.save(T/'attic/light/real_a0.png');np.savez('/tmp/acb-lab/light/real.npz',a=a,b=b,n=NEW_,t=t,za=za,zb=zb,nn=n)
    print('mean',m,'corner on sunlit/shaded: ',t[~sky(a)].mean())

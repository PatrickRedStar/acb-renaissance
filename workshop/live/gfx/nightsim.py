"""nightsim.py: примерка ночного притемнения на готовых кадрах. Маска: тёплый свет огня (красный > зелёный > синий) остаётся, остальное темнее; небо не отличаем, оно и так чёрное."""
import sys; from PIL import Image, ImageDraw; import numpy as np
LW=np.array([.2126,.7152,.0722]); lin=lambda a:np.where(a<=.04045,a/12.92,((a+.055)/1.055)**2.4); srgb=lambda a:np.where(a<=.0031308,a*12.92,1.055*np.maximum(a,1e-9)**(1/2.4)-.055)
ss=lambda a,b,x:(lambda t:t*t*(3-2*t))(np.clip((x-a)/(b-a),0,1))
def night(img,D):
    x=lin(img); y=x@LW; w=np.minimum(x[...,0]-x[...,1],1.4*(x[...,1]-x[...,2]))/np.maximum(y,1e-4); fire=ss(.12,.45,w)*ss(.01,.06,y); return srgb(x*(1-D*(1-fire))[...,None]),fire
if __name__=='__main__':
    o=Image.new('RGB',(1930,1635)); d=ImageDraw.Draw(o)
    for i,n in enumerate(('night0/roam_33','night0/roam_36','roam_37')):
        a=np.asarray(Image.open(f'shots/{n}.png').convert('RGB').resize((1280,720),Image.LANCZOS))/255.; b,f=night(a,float(sys.argv[1]))
        for j,q in enumerate((a,b)): o.paste(Image.fromarray((q*255+.5).clip(0,255).astype('u1')).resize((960,540)),(j*965,i*545))
        g=lambda q:(lin(q)@LW)**(1/2.2); print(n,'средняя %.2f > %.2f'%(g(a).mean(),g(b).mean()),'огня %.0f%%'%(f.mean()*100))
    o.save('shots/night_%s.jpg'%sys.argv[1],quality=88)

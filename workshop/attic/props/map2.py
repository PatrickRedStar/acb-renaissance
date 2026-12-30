import numpy as np;from PIL import Image,ImageDraw
b=open('here.bin','rb');n=np.fromfile(b,'<i4',1)[0];c=np.fromfile(b,'<f4',3);P=np.fromfile(b,'<f4',n*9).reshape(-1,3,3);F=np.fromfile(b,'<i4',n)
R=22;S=24;N=2*R*S;im=Image.new('RGB',(N,N));d=ImageDraw.Draw(im);up=np.cross(P[:,1]-P[:,0],P[:,2]-P[:,0]);nz=up[:,2]/(np.linalg.norm(up,axis=1)+1e-9);q=lambda x,y:((x-c[0]+R)*S,(c[1]+R-y)*S)
near=(abs(P[:,:,:2].mean(1)-c[:2])<R+3).all(1)&(P[:,:,2].min(1)>-3)
for t,k in zip(P[near&(nz>.6)&(P[:,:,2].max(1)<6)],F[near&(nz>.6)&(P[:,:,2].max(1)<6)]): d.polygon([q(*v[:2]) for v in t],fill=(40,95,40) if k&1 else (45,45,90))
m=near&(abs(nz)<.1)&(P[:,:,2].min(1)<4.9)&(P[:,:,2].max(1)>4.7)
for t,k in zip(P[m],F[m]): d.line([q(*v[:2]) for v in t]+[q(*t[0,:2])],fill=(230,60,200) if k&2 else (150,150,150),width=2)
col={0:(0,255,0),1:(255,255,255),2:(120,120,0),3:(255,150,0),4:(150,0,150),5:(0,220,255),6:(255,60,200),7:(0,0,255),8:(255,0,0),10:(255,255,0),12:(180,255,180)}
for l in open('spots0.txt'):
    w=l.split()
    if w[0]!='0' or w[1]=='2': continue
    x,y,nx,ny=map(float,w[2:6]);X,Y=q(x,y);X2,Y2=q(x+nx*.7,y+ny*.7);d.line([X,Y,X2,Y2],fill=col.get(int(w[1]),(255,255,255)),width=3);d.ellipse([X2-3,Y2-3,X2+3,Y2+3],fill=col.get(int(w[1]),(255,255,255)))
im.save('map2.png')

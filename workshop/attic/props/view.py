from r import *
import subprocess
T=__import__('os').path.abspath(__file__+'/../../../..')+'/workshop'
name,off,own,D,side_,out=sys.argv[1],sys.argv[2],int(sys.argv[3]),float(sys.argv[4]),float(sys.argv[5]),sys.argv[6];bare='--bare' in sys.argv
b=open(f'h{off}.bin','rb').read();o=0;OWN=[]
while o<len(b):
    nv,nt,sol=np.frombuffer(b,'<i4',3,o);o+=12;V=np.frombuffer(b,np.dtype([('p','<f4',3),('n','u1',4),('t','u1',4),('c','u1',4),('uv','<i2',2),('ao','u1',4)]),nv,o);o+=32*nv;I=np.frombuffer(b,'<u2',3*nt,o).reshape(-1,3);o+=6*nt;OWN.append((V,I,sol))
K=[(int(w[2]),[float(x) for x in w[3:11]],int(w[11])) for w in (l.split() for l in open(f'h{off}.txt')) if w[1]==name]
k0,x0,_=[q for q in K if q[2]==own][0];G0=x0[7];n=np.array([x0[4],-x0[3],0.]);side=np.array([-n[1],n[0],0]);at=np.array([x0[0],x0[1],G0+(x0[2]-G0-.35 if k0==7 else 1.4)])
cam=at+n*D+side*D*side_;cam[2]=G0+1.7;at=at+np.array([0,0,.35 if D>8 else 0]);z=np.load(f'{T}/meshes/data/{name.replace("@"," ")}');fo=float(off);p=z['p'].astype(float)+[fo,fo*.7,0]
r=R(1300,900,cam,at,1000 if D<8 else 1150,n*.55+side*.9+np.array([0,0,1.1]))
xs=np.linspace(-24,24,33);Q=np.array([[at[0]+x,at[1]+y,G0] for y in xs for x in xs]);I=[(j*33+i+d[0],j*33+i+d[1],j*33+i+d[2]) for j in range(32) for i in range(32) for d in((0,1,34),(0,34,33))]
r.draw(Q,np.tile([0,0,1.],(len(Q),1)),np.tile([1.,0,0],(len(Q),1)),np.ones((len(Q),3))*.9,Q[:,:2]*.35,np.ones(len(Q)),I,(None,'55b92664'))
dec=lambda q:(q[:,:3].astype(float)-127)/127
for (v0,vn,f0,fn),k in zip(z['sub'],z['key']):
    if not k: continue
    F=z['faces'][f0:f0+fn];c=np.abs(p[F]-at);F=F[c[:,:,:2].min(1).max(1)<16];r.draw(p,dec(z['normal']),dec(z['tangent']),np.ones((len(p),3)),z['uv'].astype(float),np.ones(len(p)),F,(None,str(k).zfill(8)))
if not bare:
    subprocess.run(['./sh',*map(str,cam)],input='\n'.join(' '.join(map(str,[k,*x])) for k,x,_ in K).encode(),check=True)
    for k,x,i in K:
        if i>=0: r.own(OWN[i],k,x[:3],x[3],x[4])
        else: r.prop(k,int(np.linalg.norm(np.array(x[:3])-cam)>12),x[:3],x[3],x[4])
    r.shadow(np.fromfile('sh.bin',np.dtype([('p','<f4',3),('n','u1',4),('t','u1',4),('c','u1',4),('uv','<i2',2),('ao','u1',4)])))
r.save(out);np.save(out+'.npy',r.img)

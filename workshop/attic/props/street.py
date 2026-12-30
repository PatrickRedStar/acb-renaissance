from r import *
K=[l.split() for l in open('keys.txt')];K=[k[0] if len(k[0])==8 else '' for k in K]
b=open('here.bin','rb');n=np.fromfile(b,'<i4',1)[0];c=np.fromfile(b,'<f4',3);P=np.fromfile(b,'<f4',n*9).reshape(-1,3,3).astype(float);F=np.fromfile(b,'<i4',n);G=np.fromfile(b,'<i4',n)
it=[l.split() for l in open('live0.txt')]
def shot(cam,at,out):
    r=R(1200,760,cam,at,820,[.5,-.6,1.1]);m=(abs(P[:,:,:2].mean(1)-np.array(at)[:2])<16).all(1)&(P[:,:,2].min(1)>-3)&(P[:,:,2].min(1)<16)
    for g in np.unique(G[m]):
        q=P[m&(G==g)];nn=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]);l=np.linalg.norm(nn,axis=1);q=q[l>1e-7];nn=nn[l>1e-7]/l[l>1e-7,None];V=q.reshape(-1,3);N=np.repeat(nn,3,0)
        t=np.cross([0,0,1.],N);tl=np.linalg.norm(t,axis=1);t[tl<.1]=[1,0,0];t/=np.linalg.norm(t,axis=1)[:,None];s=np.cross(N,t);uv=np.stack([(V*t).sum(1),-(V*s).sum(1)],1)*.35
        try: r.draw(V,N,t,np.ones((len(V),3)),uv,np.ones(len(V)),np.arange(len(V)).reshape(-1,3),(None,K[g] or '55b92664'))
        except Exception as e: r.draw(V,N,t,np.ones((len(V),3))*.6,uv*0,np.ones(len(V)),np.arange(len(V)).reshape(-1,3),(None,'55b92664'))
    for w in it:
        k=int(w[0]);
        if k<7: r.prop(k,0,[float(x) for x in w[1:4]],float(w[4]),float(w[5]))
    r.save(out)
S_=[w for w in it if int(w[0])<5]
for i,w in enumerate(S_[:4]):
    p=np.array([float(x) for x in w[1:4]]);nn=p[:2]-np.array([float(w[6]),float(w[7])]);nn/=np.linalg.norm(nn)+1e-9;sd=np.array([-nn[1],nn[0]]);shot([*(p[:2]+nn*3.6+sd*1.8),p[2]+1.7],[*p[:2],p[2]+.7],f's{i}.png')
im=Image.new('RGB',(1200,760));[im.paste(Image.open(f's{i}.png').convert('RGB').resize((600,380)),(i%2*600,i//2*380)) for i in range(min(4,len(S_)))];im.save('street.png')

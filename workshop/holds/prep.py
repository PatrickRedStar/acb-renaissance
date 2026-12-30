import numpy as np,glob,re,sys
P=sys.argv[1];t=open(sys.argv[2]+'/next/props/props_keys.h').read()
K={n:set(int(x,16) for x in re.findall('0x([0-9a-f]{8})',b)) for n,b in re.findall(r'(PR_\w+)\[\] = \{(.*?)\};',t,re.S)}
out=open('real.bin','wb');idx=open('real.txt','w');n=0
for f in sorted(glob.glob(P+'/meshes/data/*LOD0*.npz')):
    z=np.load(f,allow_pickle=False);p=z['p'].astype('f4');F=z['faces'];N=z['normal'];R=[]
    if n==0: print({k:(z[k].shape,z[k].dtype) for k in z.files},z['key'][:5],z['sub'][:3])
    for (v0,vn,f0,fn),k in zip(z['sub'],z['key']):
        k=int(str(k) or '0',16) if not isinstance(k,(int,np.integer)) else int(k)
        if k in K['PR_LOW']: continue
        fl=(1 if k in K['PR_GROUND'] else 0)|(2 if k in K['PR_DOOR'] else 0)|(4 if k in K['PR_WINDOW'] else 0)
        t=F[f0:f0+fn];q=p[t];g=np.cross(q[:,1]-q[:,0],q[:,2]-q[:,0]);l=np.linalg.norm(g,axis=1);o=l>1e-9;q=q[o];g=g[o]/l[o,None]
        m=((N[t[o]][:,:,:3].astype('f4')-127)/127).sum(1);g[(g*m).sum(1)<0]*=-1
        a=np.zeros((len(q),13),'f4');a[:,:9]=q.reshape(-1,9);a[:,9:12]=g;a[:,12]=np.array([fl]*len(q),'i4').view('f4');R.append(a)
    if not R: continue
    a=np.concatenate(R);lo=a[:,:9].reshape(-1,3).min(0);hi=a[:,:9].reshape(-1,3).max(0)
    np.array([len(a)],'i4').tofile(out);np.array([lo,hi],'f4').tofile(out);a.tofile(out);idx.write(f.split('/')[-1].replace(' ','@')+'\n');n+=1
print(n)

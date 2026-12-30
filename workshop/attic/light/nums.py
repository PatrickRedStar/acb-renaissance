from sim import *
def st(n,a):
    h,w=a.shape[:2];m=np.ones((h,w),bool)
    if n!='REF':m[int(.05*h):int(.19*h),int(.55*w):]=0;m[int(.7*h):,int(.72*w):]=0;m[int(.83*h):,:int(.19*w)]=0;m[int(.28*h):,int(.4*w):int(.56*w)]=0
    s=sky(a);m&=~s;l=lin(a);y=np.sqrt(l@LW);mx,mn=a.max(-1),a.min(-1);S=(mx-mn)/np.maximum(mx,1e-3);o=[n,np.round(np.percentile(y[m],[5,25,50,75,95]),2)]
    for k,q in(('shade',y<.35),('sun',y>.5)):
        q=q&m
        if q.sum()>500:c=l[q].mean(0);o.append('%s %.2f sat%.2f R/G%.2f B/G%.2f'%(k,q.sum()/m.sum(),S[q].mean(),c[0]/c[1],c[2]/c[1]))
    if s.sum()>3000:c=l[s].mean(0);o.append('sky y%.2f sd%.3f sat%.2f'%(y[s].mean(),y[s].std(),S[s].mean()))
    print(*o)
if __name__=='__main__':
    st('REF',img(T/'concept/city/concept.png'))
    for f in ['build06_0','build06b_0','build06b_3','build06c_0','build08_a0','build08_0','build08_1','build08_2','build08_3','build08b_0','build08b_1','build08b_2','build08b_3','build08c_0','build08c_3']:st(f,img(T/'live/shots'/(f+'.png')))

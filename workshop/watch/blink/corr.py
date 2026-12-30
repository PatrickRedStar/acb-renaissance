"""corr.py CLIP START_EPOCH: do the repeated pictures depend on GPU time or on the moment of capture after Present?"""
import sys,csv,numpy as np
S=sys.argv[1]; r=[x for x in csv.DictReader(open('run-171610/round-01/engine-frames.csv')) if x['gpu_ms']]
t=np.array([float(x['epoch']) for x in r]); g=np.array([float(x['gpu_ms']) for x in r]); iv=np.array([float(x['interval_ms'] or 0) for x in r]); pr=np.array([float(x['present_ms']) for x in r])
h=np.load(S+'.hits.npy'); pts=np.loadtxt(S+'.pts')+float(sys.argv[2]); i=np.clip(np.searchsorted(t,pts),1,len(t)-1)-1; hit=np.isin(np.round(pts,4),np.round(h,4)); al=pts-t[i]
ok=(pts>t[0])&(pts<t[-1])
for n,v in (('gpu_ms',g[i]),('interval',iv[i]),('present_ms',pr[i]),('since present ms',al*1000)):
    print(n,'hit',np.percentile(v[hit&ok],[5,25,50,75,95]).round(1),'other',np.percentile(v[~hit&ok],[5,25,50,75,95]).round(1))
for lo,hi in ((0,6),(6,10),(10,13),(13,16),(16,20),(20,30),(30,99)):
    m=ok&(g[i]>=lo)&(g[i]<hi); print('gpu %d-%d ms: captured %d, back %d'%(lo,hi,m.sum(),(hit&m).sum()))
for lo,hi in ((0,2),(2,5),(5,8),(8,11),(11,14),(14,17),(17,40)):
    m=ok&(al*1000>=lo)&(al*1000<hi); print('after present %d-%d ms: captured %d, back %d'%(lo,hi,m.sum(),(hit&m).sum()))

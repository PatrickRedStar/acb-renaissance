"""Кадры (fr) + выборка процессора (psamp) -> чем заняты потоки в долгих кадрах против обычных. stut.py кадры.txt ps.bin ps.maps ps.thr [порог мс]"""
import sys,re,bisect,collections,numpy as np
t=np.array([float(x) for x in open(sys.argv[1])]); f=[t[0]]
for x in t:
    if x-f[-1]>.002: f.append(x)
f=np.array(f); d=np.diff(f)*1000; th=float(sys.argv[5]) if len(sys.argv)>5 else 21
R=np.fromfile(sys.argv[2],np.dtype([('t','<u8'),('tid','<u4'),('k','<u4'),('ip','<u8')])); R=R[np.argsort(R['t'])]; tm=R['t']/1e9
M=[]
for l in open(sys.argv[3]):
    m=re.match(r'([0-9a-f]+)-([0-9a-f]+) (\S+) (\S+) \S+ \S+\s*(.*)',l); M.append((int(m[1],16),int(m[2],16),m[5].split('/')[-1] or 'анон',m[3]))
S=[m[0] for m in M]; last=''; base={}
for a,b,n,p in M:
    if n not in ('анон',''): base.setdefault(n,a)
def where(ip):
    if ip>=1<<47: return 'ядро',0
    i=bisect.bisect_right(S,ip)-1
    if i<0 or ip>=M[i][1]: return '?',ip
    n=M[i][2]
    if n=='анон':      # разделы PE лежат безымянными сразу за заголовком файла
        for j in range(i,max(-1,i-12),-1):
            if M[j][2]!='анон': n=M[j][2]+'*'; break
    return n,ip-base.get(n.rstrip('*'),M[i][0])
T=dict(l.split(None,1) for l in open(sys.argv[4]) if ' ' in l.strip()); T={int(k):v.strip() for k,v in T.items()}
W=[where(int(x)) for x in R['ip']]; hz=1500/1000; cnt=collections.Counter(R['tid'].tolist()); main=cnt.most_common(8)
print('кадров',len(d),'средний %.2f мс, 95%% %.1f, 99%% %.1f, макс %.1f; дольше 20: %d, 25: %d, 50: %d'%(d.mean(),*np.percentile(d,[95,99]),d.max(),(d>20).sum(),(d>25).sum(),(d>50).sum()))
dur=(R['t'][-1]-R['t'][0])/1e9; print('потоки, % ядра:',', '.join(f'{T.get(k,"?")}:{k} {100*v/dur/1500:.0f}%' for k,v in main))
def prof(sel,tid=None,n=9):
    c=collections.Counter(W[i][0] for i in sel if tid is None or R['tid'][i]==tid); s=sum(c.values()); return s,', '.join(f'{k} {100*v/max(s,1):.0f}%' for k,v in c.most_common(n))
idx=np.searchsorted(f,tm)-1; ok=(idx>=0)&(idx<len(d)); slow=np.nonzero(d>th)[0]; norm=set(np.nonzero(d<18.5)[0].tolist()); ns=[i for i in np.nonzero(ok)[0] if idx[i] in norm]
print('\nОбычный кадр:'); 
for k,_ in main[:5]: s,p=prof(ns,k); print(f'  {T.get(k,"?")}:{k} {s/hz/max(len(norm),1):.1f} мс: {p}')
print('\nДолгие кадры:')
for j in slow[np.argsort(-d[slow])][:14]:
    q=[i for i in np.nonzero(idx==j)[0]]; print(f'- {d[j]:.0f} мс, на {f[j]-f[0]:.1f} с'); c=collections.Counter(R['tid'][q].tolist())
    for k,v in c.most_common(5): s,p=prof(q,k,6); print(f'    {T.get(k,"?")}:{k} занят {v/hz:.0f} мс: {p}')

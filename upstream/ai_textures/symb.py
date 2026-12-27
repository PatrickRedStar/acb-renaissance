"""Выборки psamp внутри модуля -> функции по карте компоновщика. symb.py ps.bin ps.maps m.map имя_модуля база(hex) поток [ядро]"""
import sys,re,bisect,collections,numpy as np
R=np.fromfile(sys.argv[1],np.dtype([('t','<u8'),('tid','<u4'),('k','<u4'),('ip','<u8')])); base=int(sys.argv[5],16); tid=int(sys.argv[6]); F=[]
for l in open(sys.argv[3]):
    m=re.match(r'\s+[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{16})\s',l)
    if m: F.append((int(m[2],16)-0x10000000,m[1].lstrip('_')))
F.sort(); A=[x[0] for x in F]; q=R[R['tid']==tid]; ip=q['ip'].astype(np.int64)-base; s=(ip>=0)&(ip<0x2d0000); c=collections.Counter(F[max(bisect.bisect_right(A,int(x))-1,0)][1] for x in ip[s]); dur=(R['t'].max()-R['t'].min())/1e9; print('модуль: %.2f мс на кадр при 60 FPS'%(s.sum()/1.5/dur/60))
for k,v in c.most_common(22): print('  %.3f мс  %s'%(v/1.5/dur/60,k))

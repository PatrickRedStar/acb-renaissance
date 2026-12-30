"""gapwho.py — перед каким рисованием стоит самая длинная пауза в последних кадрах (кольцо acbw.bin, только чтение)."""
import struct,os,collections,sys,time
G=(os.environ.get('ACB_GAME') or os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))+'/acbw.bin'; b=open(G,'rb').read(); H=struct.unpack_from('<1024I',b,0); hz=H[3]; NF,ND,NM=4096,262144,65536; oF=4096; oD=oF+NF*256; oM=oD+ND*32
last=H[4]; C=collections.defaultdict(list); n=0
for fr in range(last-int(sys.argv[1]) if len(sys.argv)>1 else last-150,last-2):
    f=struct.unpack_from('<64I',b,oF+(fr&4095)*256)
    if f[0]!=fr or f[63]!=fr or f[15]<1000: continue
    gap,ordn,first=f[58]*1000/hz,f[59],f[14]; s=first+ordn-1; d=struct.unpack_from('<8I',b,oD+(s&(ND-1))*32)
    if d[0]!=s or d[7]!=s: continue
    m=None
    for a in range(8):
        k=(d[2]+a*0)&65535; q=struct.unpack_from('<32I',b,oM+k*128)
        if q[0]==d[2]: m=q; break
    who='%08x prim %d'%(m[2],d[4]) if m else '?'; C[who].append((gap,f[4]*1000/hz,ordn,f[15])); n+=1
print('кадров разобрано',n,'последний',last)
for w,v in sorted(C.items(),key=lambda t:-len(t[1]))[:7]: g=sorted(x[0] for x in v); print('PS %-22s кадров %4d, пауза медиана %.2f, наибольшая %.2f мс'%(w,len(v),g[len(g)//2],g[-1]))

"""What changed between two recorded maps: anonymous regions by size class, and the new or grown pieces."""
import gzip,re,sys,collections
def rd(f):
    r=[]
    for l in gzip.open(f,'rt'):
        m=re.match(r'([0-9a-f]+)-([0-9a-f]+) (\S+) \S+ \S+ (\d+)\s*(.*)',l); a,b=int(m[1],16),int(m[2],16)
        if a>=1<<32: break
        if m[3][:3]=='---' and m[4]=='0': continue
        n=m[5]; k='nv' if 'nvidia' in n else 'winemap' if 'wine-mapping' in n else 'file' if n and n[0]!='[' else 'anon'
        r.append((a,min(b,1<<32),k,m[3]))
    return r
def pages(r): return {k:set(p for a,b,x,_ in r if x==k for p in range(a>>16,(b+65535)>>16)) for k in ('nv','winemap','file','anon')}
A,B=rd(sys.argv[1]),rd(sys.argv[2]); pa,pb=pages(A),pages(B)
for k in pa: print('%-8s %5d -> %5d MB  new %d gone %d'%(k,len(pa[k])>>4,len(pb[k])>>4,len(pb[k]-pa[k])>>4,len(pa[k]-pb[k])>>4))
new=sorted(pb['anon']-pa['anon']); runs=[]
for p in new:
    if runs and runs[-1][1]==p: runs[-1][1]+=1
    else: runs.append([p,p+1])
c=collections.Counter((b-a)*64 for a,b in runs); print('new anon pieces (KB:count)',sorted(c.items(),reverse=True)[:14],'below 2 GB MB',sum(p<0x8000 for p in new)>>4)

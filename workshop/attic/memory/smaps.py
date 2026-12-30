import sys,re,collections
pid=sys.argv[1]; R=[]; r=None
for l in open(f'/proc/{pid}/smaps',errors='replace'):
    m=re.match(r'([0-9a-f]+)-([0-9a-f]+) (\S+) \S+ (\S+) (\d+)\s*(.*)',l)
    if m: r=[int(m[1],16),int(m[2],16),m[3],m[6].strip(),0,0]; R.append(r)
    elif l.startswith('Rss:'): r[4]=int(l.split()[1])
    elif l.startswith('Private_Dirty:'): r[5]=int(l.split()[1])
G=1<<32; low=[r for r in R if r[0]<G]; M=2**20
g=collections.Counter(); rs=collections.Counter(); n=collections.Counter()
for a,b,p,f,rss,d in low:
    k=(p[:3], 'anon' if not f else re.sub(r'\d{3,}','N',f.split('/')[-1])[:44]); g[k]+=min(b,G)-a; rs[k]+=rss; n[k]+=1
print('below 4 GB mapped %d MB, resident %d MB, pieces %d'%(sum(g.values())/M,sum(rs.values())/1024,len(low)))
for k,v in g.most_common(16): print('%7.1f MB  resident %7.1f  pieces %5d  %s %s'%(v/M,rs[k]/1024,n[k],*k))
gaps=[]; at=65536
for a,b,*_ in low:
    if a>at: gaps.append((a-at,at))
    at=max(at,b)
if at<G: gaps.append((G-at,at))
print('unmapped total %d MB, largest'%(sum(x for x,_ in gaps)/M),[('%d MB'%(s/M),hex(a)) for s,a in sorted(gaps,reverse=True)[:5]])
print('largest single mappings:')
for a,b,p,f,rss,d in sorted(low,key=lambda r:r[0]-r[1])[:22]: print('  %08x-%08x %6.1f MB resident %6.1f %s %s'%(a,min(b,G),(min(b,G)-a)/M,rss/1024,p,f[-60:]))

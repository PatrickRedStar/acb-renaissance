import gzip,re,sys
for f in sys.argv[1:]:
    L=[]
    for l in gzip.open(f,'rt'):
        m=re.match(r'([0-9a-f]+)-([0-9a-f]+) (\S+) \S+ \S+ (\d+)\s*(.*)',l); a,b=int(m[1],16),int(m[2],16)
        if a>=1<<32: break
        L.append((a,b,m[3],m[5]))
    n=u=0; big={}
    for x,y in zip(L,L[1:]):
        if x[1]==y[0] and x[2]=='rw-p' and y[2]=='---p' and x[0]%(1<<20)==0 and y[1]-x[0]==1<<20 and not x[3]: n+=1; u+=x[1]-x[0]
    for a,b,p,nm in L:
        if not nm and p=='rw-p' and a>=0xa0000000: s=(b-a)>>20; big[s]=big.get(s,0)+1 if s>=4 else 0
    print(f[-9:-3],'arenas',n,'MB',u>>20,'pieces >=4 MB above 0xa0000000',{k:v for k,v in sorted(big.items(),reverse=True) if v})

"""Used memory against the number of distinct shaders created, after the street has loaded."""
import re,sys
def rows(memf,logf,cut):
    mem=[(l.split()[0],int(re.search(r'used=(\d+)',l)[1])) for l in open(memf) if 'used=' in l]
    n=0; seen=set(); r=[]
    for l in open(logf,errors='replace'):
        m=re.match(r'([VP]S) \w+ hash\D*(\w+)',l)
        if m: n+=1; seen.add(m[0].split('hash')[1])
        elif l.startswith('MEMORY'): r.append((n,len(seen)))
    k=min(len(mem),len(r)); return [(t,u,a,b) for (t,u),(a,b) in zip(mem[-k:],r[-k:]) if t>cut]
def corr(x,y):
    n=len(x); mx=sum(x)/n; my=sum(y)/n; xy=sum((a-mx)*(b-my) for a,b in zip(x,y)); xx=sum((a-mx)**2 for a in x); yy=sum((b-my)**2 for b in y)
    return xy/xx, xy/(xx*yy)**.5
L='../../live/'
for name,m,g,cut in (('12c',L+'crash-2037/1228-201433-389799.txt',L+'crash-2037/gfx_log.txt','20:19:50'),('13',L+'mem/1228-205239-460436.txt',L+'watch/gfx_log.txt','20:53:20')):
    r=rows(m,g,cut); u=[x[1] for x in r]
    for j,w in ((2,'all created'),(3,'different')):
        print(name,w,'samples',len(r),'from',r[0][j],'to',r[-1][j],'slope MB/shader %.3f r %.2f'%corr([x[j] for x in r],u))

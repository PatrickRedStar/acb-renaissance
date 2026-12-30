"""Increments per minute: used memory against new shaders, HD megabytes loaded and Wine's own private memory."""
import re
L='../../live/'
def rows(memf,logf):
    mem=[(l.split()[0],int(re.search(r'used=(\d+)',l)[1]),int(re.search(r'gpu=(\d+)',l)[1])) for l in open(memf) if 'used=' in l]
    seen=set(); hd=0; r=[]
    for l in open(logf,errors='replace'):
        m=re.match(r'[VP]S \w+ (hash \w+)',l)
        if m: seen.add(l[:2]+m[1])
        elif (m:=re.search(r'HD (\d+) шт, (\d+) МБ.*кэш (\d+) шт (\d+) МБ, взято из кэша (\d+)',l)): hd=int(m[2])+int(m[4])
        elif l.startswith('MEMORY'): p=re.search(r'private_mb=(\d+)',l); r.append((len(seen),hd,int(p[1])))
    k=min(len(mem),len(r)); return [a+b for a,b in zip(mem[-k:],r[-k:])]
def corr(x,y):
    n=len(x); mx=sum(x)/n; my=sum(y)/n; xy=sum((a-mx)*(b-my) for a,b in zip(x,y)); xx=sum((a-mx)**2 for a in x); yy=sum((b-my)**2 for b in y)
    return 'slope %.2f r %.2f'%(xy/xx, xy/(xx*yy)**.5) if xx and yy else '-'
for name,a,b,t0 in (('12c',L+'crash-2037/1228-201433-389799.txt',L+'crash-2037/gfx_log.txt','20:19:50'),('13',L+'mem/1228-205239-460436.txt',L+'watch/gfx_log.txt','20:53:30')):
    r=[x for x in rows(a,b) if x[0]>t0][::6]; d=[[q[i]-p[i] for i in range(1,6)] for p,q in zip(r,r[1:])]
    print(name,len(d),'min | shaders:',corr([x[2] for x in d],[x[0] for x in d]),'| HD MB:',corr([x[3] for x in d],[x[0] for x in d]),'| wine private:',corr([x[4] for x in d],[x[0] for x in d]))
    print('  per minute (used gpu shaders hd private):',*(tuple(x) for x in d))

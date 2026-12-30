"""Share of the mod in the different shaders, and driver mappings against HD megabytes."""
import re
L='../../live/'
for name,mf,lf,cut in (('12c',L+'crash-2037/1228-201433-389799.txt',L+'crash-2037/gfx_log.txt','20:19:50'),('13',L+'mem/1228-205239-460436.txt',L+'watch/gfx_log.txt','20:54:00')):
    h={};seen={};own=set();kinds={}
    mem=[(l.split()[0],int(re.search(r'gpu=(\d+)',l)[1])) for l in open(mf) if 'used=' in l]; r=[];hd=0
    for l in open(lf,errors='replace'):
        m=re.match(r'([VP]S) (\w+) hash (\w+) len (\d+)',l)
        if m: h[m[2]]=(m[1],m[3]); seen[(m[1],m[3])]=int(m[4]); continue
        m=re.match(r'([^:]+): шейдер \w+ -> (\w+)',l) or re.match(r'(пряди): \w+ \w+ -> (\w+)',l)
        if m and m[2] in h: own.add(h[m[2]]); kinds.setdefault(m[1],set()).add(h[m[2]])
        m=re.search(r'HD (\d+) шт, (\d+) МБ.*кэш (\d+) шт (\d+) МБ',l)
        if m: hd=int(m[2])+int(m[4])
        if l.startswith('MEMORY'): r.append(hd)
    k=min(len(mem),len(r)); z=[(g,b) for (t,g),b in zip(mem[-k:],r[-k:]) if t>cut]
    x=[b for g,b in z]; y=[g for g,b in z]; n=len(z); mx=sum(x)/n; my=sum(y)/n; s=sum((a-mx)*(b-my) for a,b in zip(x,y))/sum((a-mx)**2 for a in x)
    print(name,'different',len(seen),'words',sum(seen.values()),'| logged as ours',len(own),'words',sum(seen[o] for o in own),{k:len(v) for k,v in kinds.items()},'| HD+cache',min(x),max(x),'gpu',min(y),max(y),'slope MB per HD MB %.3f'%s)

"""Lay the /proc log beside the game's log: time from frame rate of the MEMORY lines (every 10 s)."""
import re,sys
mem=[(l.split()[0],dict(x.split('=') for x in l.split()[1:])) for l in open(sys.argv[1]) if '=' in l]
sec=lambda t:sum(int(x)*k for x,k in zip(t.split(':'),(3600,60,1)))
ev=[]; tick=0; c=dict(vs=0,ps=0,hd=0,ca=0,hit=0,wide=0)
rows=[]
for l in open(sys.argv[2],errors='replace'):
    if re.match('VS \w+ hash',l): c['vs']+=1
    elif re.match('PS \w+ hash',l): c['ps']+=1
    elif (m:=re.search(r'HD (\d+) шт, (\d+) МБ.*кэш (\d+) шт (\d+) МБ, взято из кэша (\d+)',l)): c['hd'],c['ca'],c['hit']=int(m[2]),int(m[4]),int(m[5])
    elif l.startswith('MEMORY'):
        d=dict(re.findall(r'(\w+)=(-?\d+)',l)); rows.append((d,dict(c)))
# line the last MEMORY line up with the last sample of the running log, 10 s apart
off=int(sys.argv[3]) if len(sys.argv)>3 else 0
prev=None
n=min(len(rows),len(mem)); mem=mem[len(mem)-n-off:len(mem)-off or None]; rows=rows[-n:]
for i,((t,m),(d,c)) in enumerate(zip(mem,rows)):
    u=int(m['used'])
    if prev is None or abs(u-prev)>=25 or i==n-1: print(t,'used',u,'gpu',m['gpu'],'| free',d.get('free_mb'),'priv',d.get('private_mb'),'map',d.get('mapped_mb'),'resv',d.get('reserved_mb'),'frame',d['frame'],'| shaders',c['vs']+c['ps'],'hd',c['hd'],'cache',c['ca'],'hits',c['hit']); prev=u

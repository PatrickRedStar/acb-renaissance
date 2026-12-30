import re
mem=[]
for l in open('live/mem/1228-205239-460436.txt'):
    m=re.match(r'(\d+):(\d+):(\d+) used=(\d+) gpu=(\d+)',l)
    if m: mem.append(tuple(int(x) for x in m.groups()))
log=[]
for l in open('live/watch/gfx_log.txt',errors='replace'):
    m=re.match(r'кадр (\d+): HD (\d+) шт, (\d+) МБ, очередь (\d+), без пары (\d+), кэш (\d+) шт (\d+) МБ, взято из кэша (\d+)',l)
    if m: log.append(tuple(int(x) for x in m.groups()))
print('samples',len(mem),'log lines',len(log))
# index alignment from the start (both begin at process start; 600 frames ~ 10 s at 60 fps)
n=min(len(mem),len(log))
def run(lo,hi,name):
    flat=[0,0,0,0]; grow=[0,0,0,0]; hits=[0,0,0]
    for i in range(max(lo,1),min(hi,n)):
        ds=(log[i][2]+log[i][6])-(log[i-1][2]+log[i-1][6]); du=mem[i][3]-mem[i-1][3]; dg=mem[i][4]-mem[i-1][4]; dh=log[i][7]-log[i-1][7]
        t=flat if ds==0 else grow if ds>0 else None
        if t is not None: t[0]+=1; t[1]+=ds; t[2]+=du; t[3]+=dg
        if ds<=2 and dh>0: hits[0]+=1; hits[1]+=du; hits[2]+=dh
    print(name,'| sum flat: n=%d used %+d gpu %+d | sum grew: n=%d sum %+d used %+d gpu %+d | sum flat(<=2) but cache hits: n=%d used %+d hits %d'%(flat[0],flat[2],flat[3],grow[0],grow[1],grow[2],grow[3],hits[0],hits[1],hits[2]))
run(10,n,'whole after load ')
run(10,75,'frames 6000-45000 ')
run(75,200,'frames 45000-120000')
run(200,n,'frames 120000-end  ')
for a,b in ((75,n),(200,n)):
    print('idx %d..%d: sum %d -> %d, cache %d -> %d MB, used %d -> %d, gpu %d -> %d'%(a,n-1,log[a][2]+log[a][6],log[n-1][2]+log[n-1][6],log[a][6],log[n-1][6],mem[a][3],mem[n-1][3],mem[a][4],mem[n-1][4]))

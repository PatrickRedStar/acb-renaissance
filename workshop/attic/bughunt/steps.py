import re
mem=[]
for l in open('live/mem/1228-205239-460436.txt'):
    m=re.match(r'(\d+):(\d+):(\d+) used=(\d+) gpu=(\d+) empty=(\d+) holes=(\d+) largest_empty=(\d+) largest_hole=(\d+)',l)
    if m: mem.append(tuple(int(x) for x in m.groups()))
log=[]
for l in open('live/watch/gfx_log.txt',errors='replace'):
    m=re.match(r'кадр (\d+): HD (\d+) шт, (\d+) МБ, очередь (\d+), без пары (\d+), кэш (\d+) шт (\d+) МБ',l)
    if m: log.append(tuple(int(x) for x in m.groups()))
n=min(len(mem),len(log)); mem=mem[-n:]; log=log[-n:]
print('idx frame  HDn HDmb cacheN cacheMB sum | time used gpu empty holes lgE lgH')
for i in range(8,n):
    a=log[i]; b=mem[i]
    print('%3d %6d %4d %5d %4d %4d %5d | %02d:%02d:%02d %5d %4d %4d %5d %4d %4d'%(i,a[0],a[1],a[2],a[5],a[6],a[2]+a[6],b[0],b[1],b[2],b[3],b[4],b[5],b[6],b[7],b[8]))

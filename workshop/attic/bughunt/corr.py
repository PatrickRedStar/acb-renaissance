import re,sys
mem=[]
for l in open('live/mem/1228-205239-460436.txt'):
    m=re.match(r'(\d+):(\d+):(\d+) used=(\d+) gpu=(\d+) empty=(\d+) holes=(\d+) largest_empty=(\d+) largest_hole=(\d+)',l)
    if m: mem.append(tuple(int(x) for x in m.groups()))
log=[]
for l in open('live/watch/gfx_log.txt',errors='replace'):
    m=re.match(r'кадр (\d+): HD (\d+) шт, (\d+) МБ, очередь (\d+), без пары (\d+), кэш (\d+) шт (\d+) МБ',l)
    if m: log.append(tuple(int(x) for x in m.groups()))
print(len(mem),len(log))
# several sessions in log? detect frame resets
starts=[i for i in range(len(log)) if i==0 or log[i][0]<log[i-1][0]]
print('sessions start idx',starts,[log[i][0] for i in starts])
s=log[starts[-1]:]
print('last session lines',len(s),'last frame',s[-1][0])
# align end to end: the game still running; last mem sample ~ last log line
def reg(x,y):
    n=len(x);mx=sum(x)/n;my=sum(y)/n
    sxx=sum((a-mx)**2 for a in x);sxy=sum((a-mx)*(b-my) for a,b in zip(x,y));syy=sum((b-my)**2 for b in y)
    return sxy/sxx, sxy/(sxx*syy)**.5
for off in range(-6,7):
    pairs=[]
    for k in range(1,len(s)+1):
        j=len(mem)-k+off
        if 0<=j<len(mem) and s[-k][0]>6000: pairs.append((s[-k],mem[j]))
    x=[p[0][2]+p[0][6] for p in pairs]; 
    print(off,len(pairs),'used: slope %.3f r %.2f'%reg(x,[p[1][3] for p in pairs]),'gpu: slope %.3f r %.2f'%reg(x,[p[1][4] for p in pairs]),
      'cnt-used slope %.3f r %.2f'%reg([p[0][1]+p[0][5] for p in pairs],[p[1][3] for p in pairs]))
# detrend: regress on time too
pairs=[(s[-k],mem[len(mem)-k]) for k in range(1,len(s)+1) if s[-k][0]>6000 and len(mem)-k>=0]
import itertools
x=[p[0][2]+p[0][6] for p in pairs]; t=[p[0][0] for p in pairs]; y=[p[1][3] for p in pairs]
print('time vs used slope/r',reg(t,y),'time vs hd+cache',reg(t,x))
# first differences
dx=[x[i]-x[i+1] for i in range(len(x)-1)]; dy=[y[i]-y[i+1] for i in range(len(y)-1)]
print('diff reg',reg(dx,dy))
print('first/last',pairs[-1],pairs[0])

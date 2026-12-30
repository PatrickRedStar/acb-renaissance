"""One line per sample: MB of each kind of region of the running game, from /proc/PID/maps. Read-only."""
import re,sys,time
pid=sys.argv[1]; TOP=1<<32
def kind(a,p,ino,f):
    if p[:3]=='---' and ino=='0': return None
    if 'nvidia' in f: return 'nv_dev'
    if 'wine-mapping' in f: return 'wine_map'
    if f and f[0]!='[': return 'files'
    hi='hi' if a>=0x80000000 else 'lo'
    return 'anon_'+hi+('_x' if 'x' in p else '')
def snap():
    d={}; big={}
    for l in open('/proc/%s/maps'%pid,errors='replace'):
        m=re.match(r'([0-9a-f]+)-([0-9a-f]+) (\S+) \S+ \S+ (\d+)\s*(.*)',l); a,b=int(m[1],16),int(m[2],16)
        if a>=TOP: break
        k=kind(a,m[3],m[4],m[5]); 
        if k: d[k]=d.get(k,0)+min(b,TOP)-a; big[(a,b)]=(k,m[3])
    return d,big
if __name__=='__main__':
    for _ in range(int(sys.argv[3])):
        d,_b=snap(); print(time.strftime('%H:%M:%S'),*('%s=%d'%(k,v>>20) for k,v in sorted(d.items())),flush=True); time.sleep(float(sys.argv[2]))

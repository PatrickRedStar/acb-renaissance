#!/usr/bin/env python3
"""Address space of a running 32-bit Wine program, read from /proc. Changes nothing in it.
space.py PID [SECONDS]: one line, or one every SECONDS until the program ends. Sizes in MB.
empty: reserved by Wine or a program and unused. holes: mapped by nobody. Wine hands out both."""
import re,sys,time
TOP=1<<32
def read(lines):
    used=empty=gpu=at=hole=0; most={'empty':0,'holes':0}; at=65536
    for l in lines:
        m=re.match(r'([0-9a-f]+)-([0-9a-f]+) (\S+) \S+ \S+ (\d+)\s*(.*)',l); a,b=int(m[1],16),min(int(m[2],16),TOP)
        if a>=TOP: break
        hole+=max(0,a-at); most['holes']=max(most['holes'],a-at); at=max(at,b)
        if m[3].startswith('---') and m[4]=='0': empty+=b-a; most['empty']=max(most['empty'],b-a)
        else: used+=b-a; gpu+=(b-a)*('/dev/nvidia' in m[5] or '/dev/dri' in m[5])
    hole+=TOP-at; most['holes']=max(most['holes'],TOP-at)
    return {k:v>>20 for k,v in dict(used=used,gpu=gpu,empty=empty,holes=hole,largest_empty=most['empty'],largest_hole=most['holes']).items()}
if __name__=='__main__':
    while True:
        try: lines=open('/proc/%d/maps'%int(sys.argv[1]),errors='replace').readlines()
        except (FileNotFoundError,ProcessLookupError): lines=[]
        if not lines: sys.exit('ended')
        print(time.strftime('%H:%M:%S'),*('%s=%d'%x for x in read(lines).items()),flush=True)
        if len(sys.argv)<3: break
        time.sleep(float(sys.argv[2]))

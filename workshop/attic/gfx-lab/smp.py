import os,time,subprocess,collections
pid=int(subprocess.check_output(["pgrep","-x","ACBSP.exe"]).split()[0]); T0=time.time(); H=os.sysconf("SC_CLK_TCK")
def thr():
    o={}
    for t in os.listdir(f"/proc/{pid}/task"):
        try: s=open(f"/proc/{pid}/task/{t}/stat").read(); n=s[s.index("(")+1:s.rindex(")")]; r=s[s.rindex(")")+2:].split(); o[t]=(n,int(r[11])+int(r[12]),int(r[9]))
        except OSError: pass
    return o
def io(): return dict((k,int(v)) for k,v in (l.split(": ") for l in open(f"/proc/{pid}/io")))
G=(os.environ.get('ACB_GAME') or os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))+'/gfx_log.txt'
a=first=thr(); i=io(); g=os.path.getsize(G); rows=[]
while time.time()-T0<25:
    time.sleep(.25); b=thr(); j=io(); d=collections.Counter()
    for t,(n,c,f) in b.items(): d[n]+=c-(a[t][1] if t in a else 0)
    rows.append((round(time.time(),2),(j["rchar"]-i["rchar"])/1e6,(j["read_bytes"]-i["read_bytes"])/1e6,sum(b[t][2]-(a[t][2] if t in a else 0) for t in b),d.most_common(4))); a,i=b,j
tot=collections.Counter()
for t,(n,c,f) in a.items(): tot[n]+=c-(first[t][1] if t in first else 0)
print("потоки, % ядра:",[(n,round(c/H/25*100)) for n,c in tot.most_common(12)])
print("чтение МБ всего",round(sum(r[1] for r in rows)),"с диска",round(sum(r[2] for r in rows)))
print("всплески чтения:"); [print(r) for r in sorted(rows,key=lambda r:-r[1])[:8]]
print("всплески чужих потоков:"); [print(r) for r in rows if any(("shader" in n or "dxvk-" in n and "cs" not in n) and c>5 for n,c in r[4])][:8]

"""Every 10 s for up to 40 min: the regions below 4 GB of the running game, one gzip file per sample. Read-only."""
import gzip,os,sys,time
pid=sys.argv[1]; d=sys.argv[2]; os.makedirs(d,exist_ok=True)
for _ in range(240):
    try: s=open('/proc/%s/maps'%pid,errors='replace').read()
    except OSError: break
    if not s: break
    gzip.open(d+'/'+time.strftime('%H%M%S')+'.gz','wt').write(s); time.sleep(10)

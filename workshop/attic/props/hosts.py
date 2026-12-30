"""Which draws of the recorded frames could carry the props. The records hold the shader on the device, so a soft-shadow variant counts by the constants it reads."""
import gzip,glob,os,subprocess,sys,collections
O='/tmp/acb-lab/'; G=(os.environ.get('ACB_GAME') or os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))+'/gfx_sh/'
F=sorted(os.path.basename(p) for p in glob.glob(G+'*.ps')); R={}
for k in range(0,len(F),500): R.update((l.split()[0][:8],int(l.split()[1])) for l in subprocess.run([O+'rank',G]+F[k:k+500],capture_output=True,text=True,check=True).stdout.splitlines())
for f in sorted(glob.glob('../night/shots/*.draws.gz')):
    c=collections.Counter(); first={}; n=0; miss=0
    for l in gzip.open(f,'rt'):
        w=l.split()
        if 'ps' not in w or 'vs' not in w or '2560x1440' not in w: continue
        p=w[w.index('ps')+1]; r=R.get(p); n+=1
        if r is None: miss+=1; continue
        r&=3; c[r]+=1; first.setdefault(r,n)
    print(os.path.basename(f)[5:11],'draws',n,'sun',c[2]+c[3],'first',first.get(2,first.get(3)),'dark',c[1],'first',first.get(1),'unknown',miss)

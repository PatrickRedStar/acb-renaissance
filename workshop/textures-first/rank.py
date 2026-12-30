"""Rating of colour maps over all saved draw lists; writes rank.tsv. CPU only, reads the game folder."""
import collections as C,gzip,json,re
from pathlib import Path
T=Path(__file__).resolve().parents[1]; N=T/'night'
G=Path(__import__('os').environ.get('ACB_GAME') or Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood')/'gfx_hd'
names=json.load(open(N/'names.json'))
calls,tris,frames,pair=C.Counter(),C.Counter(),C.defaultdict(set),C.defaultdict(C.Counter); total=0; files=sorted((N/'shots').glob('*.draws.gz'))
for f in files:
    for l in gzip.open(f,'rt'):
        m=re.match(r'\d+ тр (\d+) .* текст (.*)',l)
        if not m: continue
        t=int(m[1]); s=[x.zfill(8) for x in m[2].split()]; total+=t; seen=set()
        for i,k in enumerate(s):
            if k in seen or k not in names or names[k][5]!='dif': continue
            seen.add(k); calls[k]+=1; tris[k]+=t; frames[k].add(f.name)
            for j in (i-1,i+1):
                if 0<=j<len(s) and s[j] in names and names[s[j]][5]=='nrm': pair[k][s[j]]+=1
out=['key\tname\tcalls\ttris\tshare%%\tframes/%d\tnormal\tnormal_name\tpair%%\ttex\theight'%len(files)]
for k,t in tris.most_common():
    n=pair[k].most_common(1); n,c=n[0] if n else ('-',0)
    out.append('\t'.join(map(str,(k,names[k][0],calls[k],t,round(100*t/total,2),len(frames[k]),n,names[n][0] if n in names else '-',round(100*c/calls[k]),int((G/(k+'.tex')).exists()),int((G/('w_'+k+'.tex')).exists())))))
(T/'textures-first/rank.tsv').write_text('\n'.join(out)+'\n'); print(len(files),total,len(tris))

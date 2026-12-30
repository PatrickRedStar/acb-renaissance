"""normals.py -> normals.tsv: the normal that the game really binds with each colour map.
Slots of a draw are N0..Nn-1 D0..Dn-1, so the pair is n slots apart (a plain neighbour is wrong for blended materials)."""
import collections as C,gzip,json,re,sys
from pathlib import Path
F=Path(__file__).resolve().parent;T=F.parent;N=T/'night';G=Path(__import__('os').environ.get('ACB_GAME') or Path.home()/'.local/share/Steam/steamapps/common/Assassins Creed Brotherhood')/'gfx_hd'
names=json.load(open(N/'names.json'));kind=lambda x:names[x][5] if x in names else '?'
pair=C.defaultdict(C.Counter);seen=C.Counter()
for f in (N/'shots').glob('*.draws.gz'):
    for l in gzip.open(f,'rt'):
        m=re.search(r'текст (.*)',l)
        if not m:continue
        s=[x.zfill(8) for x in m[1].split()][:8];n=0
        for x in set(s):seen[x]+=1
        while n<len(s) and kind(s[n])=='nrm':n+=1
        for j in range(n):
            if n+j<len(s) and kind(s[n+j])=='dif':pair[s[n+j]][s[j]]+=1
fam={k:l.split()[0] for l in open(F/'keys.txt') for k in l.split()[1:]}
users=C.defaultdict(C.Counter)
for d,c in pair.items():
    for n,q in c.items():users[n][d]+=q
done={}
for d in (T/'maps',T/'textures-first/maps',T/'textures-first/wave2/maps',T/'textures-first/wave3/maps'):
    for p in d.glob('*.tex'):done[p.stem]=d.parent.name
nm={}
for k,v in names.items():
    if v[5]=='nrm' and (G/(k+'.tex')).exists():nm.setdefault(v[0].replace('_NormalMap',''),[]).append(k)
out=['key\tfamily\tname\tdraws\tnormal_in_draws(count)\tnormal_by_name\tother_colours_on_that_normal\talready_delivered']
for k,f in fam.items():
    b=names.get(k,['?'])[0].replace('_DiffuseMap','');p=pair[k].most_common(2);own=nm.get(b,[]);use=p[0][0] if p else (own[0] if own else '-')
    o=[f'{x}:{fam.get(x,"done" if x in done else "-")}:{q}' for x,q in users[use].most_common(6) if x!=k]
    out.append('\t'.join((k,f,b,str(seen[k]),' '.join(f'{x}({q})' for x,q in p) or '-',' '.join(own) or '-',' '.join(o) or '-',done.get(use,'-'))))
(F/'normals.tsv').write_text('\n'.join(out)+'\n')

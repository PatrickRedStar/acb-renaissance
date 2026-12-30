"""contrast.py NEW_MAPS: brightness of each real hold's front against the wall 25 cm below and 15 cm above, installed maps against new ones.
Sampled at the true UV, both layers of a wall counted. Light, dirt and the draw tint are left out."""
import collections, os, sys
import numpy as np
import holds as H
from tone import Maps, Skin
os.nice(19); OLD,NEW=Maps(),Maps(sys.argv[1]); stop=lambda a,b:np.log2((a+.005)/(b+.005)); R=[]
for i in dict.fromkeys(int(l.split('\t')[0]) for l in open(H.HERE/'supports.tsv').readlines()[1:]):
    s=Skin(i); hs=[h for h in H.holds(i,s.tri,s.key) if h['kind']=='ledge' and .02<=h['out']<=.6]
    if not hs or not any(x in s.name for x in ('House','Frontage','Loggia','Wall','Arch','Castel','Aqueduct','Appendice','Balcony','Dormer')): continue
    for h in hs:
        q=s.near(h); f=min(.05,h['front']); L=[s.look(h,z,q) for z in (f*.5,.25,-.15)]; v=[[s.luma(l,m) for l in L] for m in (OLD,NEW)]
        if any(x[0][0] is None or x[1][0] is None for x in v): continue
        R.append((v[1][0][1],v[1][1][1],*(stop(x[0][0],x[1][0]) for x in v),*(stop(x[0][0],x[2][0]) if x[2][0] is not None else 0. for x in v),h['len'],s.name,' '.join('%.2f'%x for x in (h['a']+h['b'])/2),i))
a=np.array([r[2:7] for r in R]); new=np.array([NEW.new(r[0]) or NEW.new(r[1]) for r in R]); print('holds',len(R),'with a new map on the hold or the wall',new.sum())
for name,o,n in (('below',abs(a[:,0]),abs(a[:,1])),('stronger of below and above',abs(a[:,[0,2]]).max(1),abs(a[:,[1,3]]).max(1))):
    o,n=o[new],n[new]; print(f'{name}: median stops {np.median(o):.2f} -> {np.median(n):.2f}; under 0.15: {(o<.15).mean():.2f} -> {(n<.15).mean():.2f}; lost over 0.15: {(n<o-.15).mean():.2f}, gained: {(n>o+.15).mean():.2f}')
G=collections.defaultdict(list)
with open(H.HERE/'worst_textures.tsv','w') as f:      # each hold by its stronger border, only where little is left
    W=sorted(((max(abs(a[j,[0,2]]))-max(abs(a[j,[1,3]])),j) for j in range(len(R)) if new[j]),reverse=True); f.write('house\tmesh\tx y z\thold map\twall map\tstops old\tstops new\n')
    W=[(d,j) for d,j in W if d>.15 and max(abs(a[j,[1,3]]))<.75]; print('weakened by over 0.15 to under 0.75 stops:',len(W))
    for d,j in W[:80]: f.write('\t'.join(map(str,(R[j][7],R[j][9],R[j][8],R[j][0],R[j][1],'%.2f'%max(abs(a[j,[0,2]])),'%.2f'%max(abs(a[j,[1,3]])))))+'\n')
for j,r in enumerate(R):
    if new[j]: G[r[0],r[1]].append(j)
print('hold     wall below n  metres  old   new   signed old/new (minus: hold darker)')
for d,k,g in sorted(((np.median(abs(a[g,1]))-np.median(abs(a[g,0])),k,g) for k,g in G.items() if len(g)>=8),key=lambda x:x[0]):
    print(k[0] or '-'*8,k[1] or '-'*8,'%4d %6.0f  %.2f  %.2f  %+.2f %+.2f'%(len(g),a[g,4].sum(),np.median(abs(a[g,0])),np.median(abs(a[g,1])),np.median(a[g,0]),np.median(a[g,1])),'WORSE' if d<-.1 else '')

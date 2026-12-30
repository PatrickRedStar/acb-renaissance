"""Used memory split in: Wine private, Wine views, images, driver mappings, and the rest (native allocations of the driver and others)."""
import re,sys
mem=[(l.split()[0],int(re.search(r'used=(\d+)',l)[1]),int(re.search(r'gpu=(\d+)',l)[1])) for l in open(sys.argv[1]) if 'used=' in l]
r=[];n=0;seen=set();hd=ca=0
for l in open(sys.argv[2],errors='replace'):
    m=re.match(r'([VP]S) \w+ hash (\w+)',l)
    if m: n+=1; seen.add(m[1]+m[2])
    elif (m:=re.search(r'HD (\d+) шт, (\d+) МБ.*кэш (\d+) шт (\d+) МБ',l)): hd,ca=int(m[2]),int(m[4])
    elif l.startswith('MEMORY'):
        d=dict(re.findall(r'(\w+)=(-?\d+)',l)); r.append((int(d['frame']),int(d['private_mb']),int(d.get('mapped_mb',0)),int(d.get('image_mb',0)),n,len(seen),hd,ca))
fake=int(sys.argv[3]) if len(sys.argv)>3 else 0
k=min(len(mem),len(r)); last=None
print('time used gpu | private views image rest | frame shaders different hd cache')
for (t,u,g),(f,p,w,i,a,b,h,c) in list(zip(mem[-k:],r[-k:]))[::int(sys.argv[4]) if len(sys.argv)>4 else 6]:
    p-=fake; print(t,u,g,'|',p,w,i,u-g-p-w-i,'|',f,a,b,h,c)

import random
# Pt[4096], linear probe up to 64 (blades.c:106); Rp[2048], probe 16 (blades.c:255). Fill count at first refused insert.
def first_fail(size, probes, rnd):
    t=[0]*size; n=0
    while True:
        i=rnd.randrange(size); k=0
        while k<probes and t[i]: i=(i+1)%size; k+=1
        if k==probes: return n
        t[i]=1; n+=1
rnd=random.Random(1)
for size,probes in ((4096,64),(2048,16)):
    r=sorted(first_fail(size,probes,rnd) for _ in range(300))
    print(size,probes,'first refusal after entries: min %d, 5%% %d, median %d, 95%% %d'%(r[0],r[15],r[150],r[285]))

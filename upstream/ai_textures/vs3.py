"""vs3.py — исполняет байткод vs_3_0 на процессоре через разбор ps3.run: проверка своих правок вершинных шейдеров на настоящих вершинах из игры.
run(байткод, входы {(usage, индекс): массив Nx4}, константы {номер: 4 числа}, bools) -> {(usage, индекс): Nx4}"""
import struct,numpy as np
F=np.float32
def run(b,inp,const,bools=()):
    d=struct.unpack('<%dI'%(len(b)//4),b); N=len(next(iter(inp.values()))); C=np.zeros((256,4),F); 
    for k,v in const.items(): C[k]=v
    R=np.zeros((32,N,4),F); V={}; O={}; OU={}; A=np.zeros((N,4),np.int64); i=1; MK=[None]; IF=[]
    def args(a):      # операнды, адресный регистр занимает своё слово
        q=[]; j=0
        while j<len(a): q.append((a[j],a[j+1] if a[j]>>13&1 else None)); j+=2 if a[j]>>13&1 else 1
        return q
    def src(q):
        t,rel=q; ty=(t>>28&7)|(t>>8&0x18); n=t&0x7ff
        if ty==0: x=R[n]
        elif ty==1: x=V[n]
        elif ty==2: x=np.broadcast_to(C[n],(N,4)) if rel is None else C[np.clip(n+A[:,rel>>16&3],0,255)]
        else: raise SystemExit('источник %d'%ty)
        x=x[:,[t>>16+2*k&3 for k in range(4)]]; m=t>>24&15; return {0:lambda:x,1:lambda:-x,11:lambda:np.abs(x),12:lambda:-np.abs(x)}[m]()
    def put(q,x):
        t=q[0]; ty=(t>>28&7)|(t>>8&0x18); n=t&0x7ff; m=[k for k in range(4) if t>>16+k&1]; x=np.broadcast_to(np.asarray(x,F) if np.ndim(x)==2 else np.asarray(x,F)[:,None],(N,4)); x=np.clip(np.nan_to_num(x),0,1) if t>>20&1 else x
        if ty==3: A[:,m]=np.rint(x[:,m]).astype(np.int64); return
        D=R[n] if ty==0 else O.setdefault(n,np.zeros((N,4),F)); k=MK[-1]; D[:,m]=x[:,m] if k is None else np.where(k[:,None],x[:,m],D[:,m])
    dot=lambda a,b,n:(a[:,:n]*b[:,:n]).sum(1)
    with np.errstate(all='ignore'):
        while d[i]!=0xffff:
            t=d[i]; op=t&0xffff
            if op==0xfffe: i+=1+(t>>16&0x7fff); continue
            l=t>>24&15; a=d[i+1:i+1+l]; i+=1+l
            if op==0x51: C[a[0]&0x7ff]=np.frombuffer(struct.pack('<4I',*a[1:5]),F); continue
            if op==0x1f:
                ty=(a[1]>>28&7)|(a[1]>>8&0x18); k=(a[0]&31,a[0]>>16&15); n=a[1]&0x7ff
                if ty==1: V[n]=inp[k]
                else: OU.setdefault(n,[]).append(k)
                continue
            if op==0x28: c=np.full(N,(a[0]&0x7ff) in bools); IF.append((MK[-1],c)); MK.append(c if MK[-1] is None else MK[-1]&c); continue
            if op==0x29: x,y=src((a[0],None))[:,0],src((a[1],None))[:,0]; c={1:x>y,2:x==y,3:x>=y,4:x<y,5:x!=y,6:x<=y}[t>>16&7]; IF.append((MK[-1],c)); MK.append(c if MK[-1] is None else MK[-1]&c); continue
            if op==0x2a: p,c=IF[-1]; MK[-1]=~c if p is None else p&~c; continue
            if op==0x2b: IF.pop(); MK.pop(); continue
            if op in(0x2f,0x30): continue
            q=args(a); s=[None]+[src(x) for x in q[1:]]
            r={1:lambda:s[1],2:lambda:s[1]+s[2],3:lambda:s[1]-s[2],4:lambda:s[1]*s[2]+s[3],5:lambda:s[1]*s[2],6:lambda:1/s[1],7:lambda:1/np.sqrt(np.abs(s[1])),8:lambda:dot(s[1],s[2],3),9:lambda:dot(s[1],s[2],4),10:lambda:np.minimum(s[1],s[2]),11:lambda:np.maximum(s[1],s[2]),12:lambda:(s[1]<s[2])*1.,13:lambda:(s[1]>=s[2])*1.,14:lambda:np.exp2(s[1]),15:lambda:np.log2(np.abs(s[1])),18:lambda:s[1]*(s[2]-s[3])+s[3],19:lambda:s[1]-np.floor(s[1]),0x2e:lambda:s[1],32:lambda:np.abs(s[1])**s[2],33:lambda:np.concatenate([np.cross(s[1][:,:3],s[2][:,:3]),s[1][:,:1]*0],1),35:lambda:np.abs(s[1]),36:lambda:s[1]/np.sqrt(dot(s[1],s[1],3))[:,None],37:lambda:np.stack([np.cos(s[1][:,0]),np.sin(s[1][:,0])]+[s[1][:,0]*0]*2,1)}
            if op not in r: raise SystemExit('команда %x не поддержана'%op)
            put(q[0],r[op]())
    return {k:O[n] for n,l in OU.items() for k in l if n in O}

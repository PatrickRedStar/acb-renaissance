"""Run the ps_3_0 subset used by the colour pass, on numpy arrays: straight lines and if/else, no loops."""
import numpy as np
F=np.float32
UNARY={1:lambda a:a,6:lambda a:1/a[...,:1],7:lambda a:1/np.sqrt(abs(a[...,:1])),14:lambda a:np.exp2(a[...,:1]),
       15:lambda a:np.log2(abs(a[...,:1])),19:lambda a:a-np.floor(a),35:abs,
       36:lambda a:a/np.sqrt((a[...,:3]**2).sum(-1,keepdims=True)),37:lambda a:np.concatenate([np.cos(a[...,:1]),np.sin(a[...,:1]),0*a[...,:2]],-1)}
MULTI={2:lambda a,b:a+b,4:lambda a,b,c:a*b+c,5:lambda a,b:a*b,8:lambda a,b:(a[...,:3]*b[...,:3]).sum(-1,keepdims=True),
       9:lambda a,b:(a*b).sum(-1,keepdims=True),10:np.minimum,11:np.maximum,18:lambda a,b,c:a*b+(1-a)*c,
       88:lambda a,b,c:np.where(a>=0,b,c),90:lambda a,b,c:(a[...,:2]*b[...,:2]).sum(-1,keepdims=True)+c}


def steps(w):
    i=1
    while w[i]!=0xffff:
        op=w[i]&0xffff; n=w[i]>>16&0x7fff if op==0xfffe else w[i]>>24&15
        if op!=0xfffe: yield op|(w[i]&0x70000 if op==0x29 else 0),w[i+1:i+1+n]      # ifc keeps its comparison
        i+=1+n


def count(w):
    ops=[op for op,_ in steps(w) if op not in (0x1f,0x51)]
    return len(ops),ops.count(0x5f)


def run(w,uv,const,tex,vpos=None):
    """tex: {sampler: f(coords)->rgba}; const: {register: four floats}."""
    regs={}; const=dict(const); inputs={}; on=[np.ones(uv.shape[:-1],bool)]      # on: the pixels taking each open branch
    def kind(t): return (t>>28&7)|(t>>8&0x18),t&0x7ff
    def read(t):
        k,n=kind(t)
        v=np.asarray(const.get(n,(0,)*4),F) if k==2 else regs.get(n) if k==0 else vpos if k==17 else uv
        if v is None or k not in (0,1,2,17): raise ValueError('Unset register %d:%d'%(k,n))
        v=v[...,[t>>s&3 for s in (16,18,20,22)]]
        m=t>>24&15
        if m not in (0,1,11,12): raise ValueError('Source modifier %d'%m)
        if m>=11: v=abs(v)
        return -v if m in (1,12) else v
    for op,a in steps(w):
        if op==0x1f: continue
        if op==0x51: const[a[0]&0x7ff]=np.array(a[1:],np.uint32).view(F); continue
        if op&0xffff==0x29: x,y=(read(q)[...,0] for q in a); on.append(on[-1]&(None,x>y,x==y,x>=y,x<y,x!=y,x<=y)[op>>16]); continue
        if op==0x2a: on[-1]=on[-2]&~on[-1]; continue
        if op==0x2b: on.pop(); continue
        with np.errstate(all='ignore'):
            if op==0x5f: v=tex[a[2]&0x7ff](read(a[1]))
            elif op in UNARY: v=UNARY[op](read(a[1]))
            elif op in MULTI: v=MULTI[op](*map(read,a[1:]))
            else: raise ValueError('Opcode %#x'%op)
        k,n=kind(a[0]); n=n if k==0 else -1-n
        if a[0]>>20&1: v=np.clip(v,0,1)
        old=regs.get(n); new=np.zeros(uv.shape[:-1]+(4,),F) if old is None else old.copy()
        v=np.broadcast_to(v,new.shape)
        for c in range(4):
            if a[0]>>16+c&1: new[...,c]=np.where(on[-1],v[...,c],new[...,c])
        regs[n]=new
    return regs[-1]

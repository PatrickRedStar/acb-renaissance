"""ps3.py — исполняет байткод ps_3_0 на процессоре (numpy), с if/else и циклами rep (без break); производные нулевые: проверка своих шейдеров, пока игра занимает видеокарту.
run(файл, входы, константы, картинки) -> RGBA. входы: {('TEXCOORD',0): массив HxWx4, 'VPOS': ...}; константы: {номер: 4 числа}; картинки: {слот: (массив, 'clamp'|'wrap'|'point')}, 3D — массив D,H,W,каналы."""
import struct,numpy as np
F=np.float32; RT={0:'r',1:'v',2:'c',10:'s',17:'m',8:'o',9:'d'}
def fetch(t,uv,mode):
    if mode=='point': h,w=t.shape[:2]; g=lambda a,n: np.clip(np.floor(np.nan_to_num(a,posinf=0,neginf=0)*n).astype(np.int64),0,n-1); return t[g(uv[...,1],h),g(uv[...,0],w)]      # без сглаживания: глубина
    dim=t.ndim-1; S=t.shape[:dim][::-1]; I=[]; W=[]
    for k in range(dim):
        n=S[k]; x=np.nan_to_num(uv[...,k],posinf=0,neginf=0)*n-.5; i=np.floor(x); f=(x-i).astype(F); i=i.astype(np.int64); g=(lambda a,n=n: a%n) if mode=='wrap' else (lambda a,n=n: np.clip(a,0,n-1)); I.append((g(i),g(i+1))); W.append((1-f,f))
    o=0
    for c in range(1<<dim):
        w=1; ix=[]
        for k in range(dim): b=c>>k&1; w=w*W[k][b]; ix.append(I[k][b])
        o=o+t[tuple(ix[::-1])]*w[...,None]
    return o
def run(path,inp,const,tex,shape,bools=()):
    b=open(path,'rb').read() if isinstance(path,str) else path; d=struct.unpack('<%dI'%(len(b)//4),b); H,W=shape; Z=np.zeros((H,W,4),F); R={}; C={k:np.asarray(v,F).reshape(4) for k,v in const.items()}; V={}; i=1; out={}; MK=[None]; IF=[]; LP=[]; CI={}; run.kill=None
    def src(t):
        ty=(t>>28&7)|(t>>8&0x18); n=t&0x7ff; x=R.get(n,Z) if ty==0 else V[n] if ty==1 else V['VPOS'] if ty==17 else np.broadcast_to(C.get(n,np.zeros(4,F)),(H,W,4)); w=[t>>16+2*k&3 for k in range(4)]; x=x if w==[0,1,2,3] else x[...,w]; m=t>>24&15
        return {0:lambda:x,1:lambda:-x,11:lambda:np.abs(x),12:lambda:-np.abs(x)}[m]()
    def put(t,x):
        ty=(t>>28&7)|(t>>8&0x18); n=t&0x7ff; m=[k for k in range(4) if t>>16+k&1]; x=np.broadcast_to(x if isinstance(x,np.ndarray) and x.ndim==3 else np.asarray(x)[...,None],(H,W,4)); x=np.clip(np.nan_to_num(x),0,1) if t>>20&1 else x; D=R if ty==0 else out
        if ty not in(0,8): raise SystemExit('запись в %d'%ty)
        a=D[n].copy() if n in D else np.zeros((H,W,4),F); q=MK[-1]; a[...,m]=x[...,m] if q is None else np.where(q[...,None],x[...,m],a[...,m]); D[n]=a.astype(F)
    dot=lambda a,b,n: (a[...,:n]*b[...,:n]).sum(-1)[...,None].repeat(4,-1); n=0
    with np.errstate(all='ignore'):
        while d[i]!=0xffff:
            t=d[i]; op=t&0xffff
            if op==0xfffe: i+=1+(t>>16&0x7fff); continue
            l=t>>24&15; a=d[i+1:i+1+l]; i+=1+l; n+=1
            if op==0x51: C[a[0]&0x7ff]=np.frombuffer(struct.pack('<4I',*a[1:5]),F); continue
            if op==0x1f:
                ty=(a[1]>>28&7)|(a[1]>>8&0x18)
                if ty==1: V[a[1]&0x7ff]=inp[({5:'TEXCOORD',10:'COLOR'}[a[0]&31],a[0]>>16&15)]
                elif ty==17: V['VPOS']=inp['VPOS']
                continue
            if op in(0x28,0x29):      # if: ветви считаются обе, пишется по маске
                if op==0x28: c=np.full((H,W),(a[0]&0x7ff) in bools)
                else: x,y=src(a[0])[...,0],src(a[1])[...,0]; c={1:x>y,2:x==y,3:x>=y,4:x<y,5:x!=y,6:x<=y}[t>>16&7]
                IF.append((MK[-1],c)); MK.append(c if MK[-1] is None else MK[-1]&c); continue
            if op==0x2a: p,c=IF[-1]; MK[-1]=~c if p is None else p&~c; continue
            if op==0x2b: IF.pop(); MK.pop(); continue
            if op==0x30: CI[a[0]&0x7ff]=a[1]; continue
            if op==0x2f: continue
            if op==0x26: LP.append([i,CI.get(a[0]&0x7ff,1)]); assert LP[-1][1]>0; continue      # цикл с постоянным числом проходов
            if op==0x27:
                LP[-1][1]-=1
                if LP[-1][1]>0: i=LP[-1][0]
                else: LP.pop()
                continue
            if op==0x41: k=(R[a[0]&0x7ff][...,:3]<0).any(-1); k=k if MK[-1] is None else k&MK[-1]; run.kill=k if run.kill is None else run.kill|k; continue      # отсеянные точки
            s=[None]+[src(x) if not (x>>28&7==2 and (x>>8&0x18)==8) else x&0x7ff for x in a[1:]]
            if op==1: r=s[1]
            elif op==2: r=s[1]+s[2]
            elif op==3: r=s[1]-s[2]
            elif op==4: r=s[1]*s[2]+s[3]
            elif op==5: r=s[1]*s[2]
            elif op==6: r=1/s[1]
            elif op==7: r=1/np.sqrt(np.abs(s[1]))
            elif op==8: r=dot(s[1],s[2],3)
            elif op==9: r=dot(s[1],s[2],4)
            elif op==10: r=np.fmin(s[1],s[2])
            elif op==11: r=np.fmax(s[1],s[2])
            elif op==12: r=(s[1]<s[2]).astype(F)
            elif op==13: r=(s[1]>=s[2]).astype(F)
            elif op==14: r=np.exp2(s[1])
            elif op==15: r=np.log2(np.abs(s[1]))
            elif op==18: r=s[1]*(s[2]-s[3])+s[3]
            elif op==19: r=s[1]-np.floor(s[1])
            elif op==32: r=np.abs(s[1])**s[2]
            elif op==33: r=np.concatenate([np.cross(s[1][...,:3],s[2][...,:3]),Z[...,:1]],-1)
            elif op==35: r=np.abs(s[1])
            elif op==36: r=s[1]/np.sqrt(dot(s[1],s[1],3))
            elif op==37: r=np.stack([np.cos(s[1][...,0]),np.sin(s[1][...,0]),Z[...,0],Z[...,0]],-1)
            elif op==88: r=np.where(s[1]>=0,s[2],s[3])
            elif op==90: r=dot(s[1],s[2],2)+s[3]
            elif op in(0x5b,0x5c): r=Z
            elif op in(0x42,0x5f,0x5d): T,m=tex[s[2]]; r=fetch(T,s[1],m); r=np.concatenate([r,np.ones((H,W,4-r.shape[-1]),F)],-1) if r.shape[-1]<4 else r; sw=[a[2]>>16+2*k&3 for k in range(4)]; r=r[...,sw]
            else: raise SystemExit('команда %x не поддержана'%op)
            put(a[0],r)
    return out[0]

"""Мини-разбор шейдеров SM3: какие константы читаются и имена из CTAB. ps.py файл..."""
import sys,struct
def info(b):
    d=struct.unpack(f"<{len(b)//4}I",b); i=1; names={}; use=set(); ops=0; tex=0
    while i<len(d) and d[i]!=0xFFFF:
        t=d[i]; op=t&0xFFFF
        if op==0xFFFE:
            n=t>>16&0x7FFF
            if d[i+1]==0x42415443:
                c=b[(i+2)*4:(i+1+n)*4]; _,_,_,cnt,inf=struct.unpack_from("<5I",c,0)
                for k in range(cnt):
                    nm,rs,ri,rc,_,ti,_=struct.unpack_from("<IHHHHII",c,inf+20*k); names[("bic s"[rs] if rs<4 else "?")+str(ri)]=(c[nm:c.index(b"\0",nm)].decode(),rc)
            i+=1+n; continue
        n=t>>24&15; ops+=1; tex+=op in(0x42,0x5D,0x5F)
        for k in range(1,n+1):
            v=d[i+k]
            if v>>31 and op not in(0x51,0x1F): 
                ty=(v>>28&7)|(v>>8&0x18)
                if ty==2: use.add(v&0x7FF)
        i+=1+n
    return hex(d[0]),ops,tex,sorted(use),names
if __name__=="__main__":
    for f in sys.argv[1:]: v,o,t,u,n=info(open(f,"rb").read()); print(f[-11:],v,"команд",o,"выборок",t,"c:",u,dict(sorted((k,x) for k,x in n.items())))

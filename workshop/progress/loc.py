"""LocalizationPackage resource -> {string id: text}. Big-endian; pair dictionary plus a delta-coded index."""
import struct
def strings(x):
    d=x.find(b'\xb5\x89\x83\xd2')+4; th=x[d+5]; cnt,=struct.unpack_from('>H',x,d+6); d0=d+8
    N=[struct.unpack_from('>HH',x,d0+4*i) for i in range(cnt)]; memo={}
    def ex(i):
        if i not in memo: a,b=N[i]; memo[i]=chr(a) if b==0 else ex(b)+ex(a)
        return memo[i]
    e=d0+4*cnt; blocks,=struct.unpack_from('>H',x,e); q=e+2; base=q+12*blocks-struct.unpack_from('>I',x,q+8)[0]; out={}
    def dec(s):
        o=[]; i=0
        while i<len(s):
            c=s[i]; i+=1
            if c==255: c=s[i]<<8|s[i+1]; i+=2
            elif c>=th: c=th+(c-th)*256+s[i]; i+=1
            o.append(ex(c+1))
        return ''.join(o)
    for k in range(blocks):
        first,data,tab=struct.unpack_from('>3I',x,q+12*k); t=base+tab; n,end=struct.unpack_from('>HH',x,t); p=0
        rows=[(0,end)]+[struct.unpack_from('>HH',x,t+4+4*j) for j in range(n)]
        for delta,end in rows: out[first+delta]=dec(x[base+data+p:base+data+end]).strip('\0'); p=end
    return out

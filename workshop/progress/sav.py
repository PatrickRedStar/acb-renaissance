"""AC Brotherhood save -> list of decompressed sections."""
import ctypes, struct
lzo = ctypes.CDLL("liblzo2.so.2")
MAGIC = bytes.fromhex("33aafb5799fa0410")
def sections(b):
    out=[]; p=0
    while (p := b.find(MAGIC, p)) >= 0:
        size,=struct.unpack_from('<I', b, p-8)[:1] if not out else struct.unpack_from('<I', b, p-16)
        q=p+16; buf=b''
        while q+12<=len(b) and b[q-1]==1 or not buf:
            c,u,_=struct.unpack_from('<III', b, q); q+=12
            if u>0x8000 or c>u or not u: break
            if c==u: buf+=b[q:q+c]
            else:
                d=ctypes.create_string_buffer(u); n=ctypes.c_size_t(u)
                r=lzo.lzo2a_decompress_safe(b[q:q+c],ctypes.c_size_t(c),d,ctypes.byref(n),None)
                if r or n.value!=u: raise ValueError(f'lzo {r} {n.value}/{u} at {q:#x}')
                buf+=d.raw
            q+=c+1
        out.append(buf); p=q-1
    return out

def obj(b, p, end):
    """Object whose class hash is at p -> (class, [(name, kind, raw value, [nested objects])], next position), or None."""
    if p+12>end: return None
    c,s1,s2=struct.unpack_from('<III',b,p)
    if c<0x10000 or s1<s2+8 or p+8+s1>end: return None
    q=p+12; stop=q+s2; props=[]
    while q+17-8<=stop:
        n,name=struct.unpack_from('<II',b,q)
        if n<14 or q+4+n>stop or b[q+16]!=11: return None
        v=b[q+17:q+4+n]; kind=b[q+14]
        props.append((name,b[q+14:q+16],v,nested(v) if kind in (0x13,0x16,0x1d,0x9d) else [])); q+=4+n
    return (c,props,p+8+s1) if q==stop else None

def nested(v):
    out=[]; p=0
    while p+12<=len(v):
        o=obj(v,p,len(v)) if v[p:p+4]!=b'\0\0\0\0' else None
        if o: out.append(o[:2]); p=o[2]
        else: p+=1
    return out

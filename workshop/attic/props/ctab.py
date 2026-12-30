import struct,os,sys,glob,collections
G=(os.environ.get('ACB_GAME') or os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))+'/gfx_sh/'
def ctab(p):
    b=open(p,'rb').read(); n=len(b)//4; a=struct.unpack('<%dI'%n,b[:n*4]); i=1; con=[]; dcl=[]
    while i<n and a[i]!=0xffff:
        op=a[i]&0xffff
        if op==0xfffe:
            L=a[i]>>16&0x7fff
            if a[i+1]==0x42415443:
                t=b[(i+2)*4:(i+1+L)*4]; sz,cr,ver,nc,off=struct.unpack_from('<5I',t)
                for k in range(nc):
                    nm,rs,ri,rc,_,ti,df=struct.unpack_from('<IHHHHII',t,off+20*k)
                    s=t[nm:t.index(b'\0',nm)].decode(); con.append(('bicsx'[rs] if rs<4 else '?',ri,rc,s))
            i+=1+L; continue
        L=a[i]>>24&15
        if op==0x1f and (a[i+2]>>28&7)==1: dcl.append((a[i+1]&31,a[i+1]>>16&15,a[i+2]>>16&15,a[i+2]&0x7ff))
        i+=1+L
    return con,tuple(sorted(dcl)),n
if __name__=='__main__':
    for x in sys.argv[1:]:
        c,d,n=ctab(G+x); print(x,n); print('  dcl',d)
        for q in sorted(c): print('  ',*q)

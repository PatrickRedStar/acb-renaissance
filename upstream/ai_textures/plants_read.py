"""plants.bin от шпиона (PLDUMP) -> сетки и события. read(путь) -> meshes {id: dict}, events [(id, вкл, кадр, x,y,z, расстояние)]"""
import struct,sys,numpy as np
TY={0:(1,'<f4'),1:(2,'<f4'),2:(3,'<f4'),3:(4,'<f4'),4:(4,'u1'),5:(4,'u1'),6:(2,'<i2'),7:(4,'<i2'),8:(4,'u1'),9:(2,'<i2'),10:(4,'<i2'),15:(2,'<f2'),16:(4,'<f2')}; US={0:'pos',1:'bw',2:'bi',3:'nrm',5:'uv',6:'tan',7:'bin',10:'col'}
def read(p,vr=180,hn=16):      # vr: сколько констант вершинного шейдера писал шпион
    b=open(p,'rb').read(); o=0; M={}; E=[]
    while o+32<=len(b):
        if struct.unpack_from('<f',b,o)[0]==7777777.: q=struct.unpack_from('<8f',b,o); E.append((int(q[1]),int(q[2]),int(q[3]),*q[4:8])); o+=32; continue
        H=struct.unpack_from('<%dI'%hn,b,o)
        if H[0]!=0x48534D50: print('сбой разбора на',o); break
        i,n,nv,st,st1,ne,vh,ph,mi,leaf,D=H[1:12]; o+=4*hn; need=32+32+48+64*16+vr*16+ne*8+nv*st+nv*st1+n*6
        if o+need>len(b): break
        T=struct.unpack_from('<8I',b,o); o+=32; R=struct.unpack_from('<8I',b,o); o+=32; W=np.frombuffer(b,'<f4',12,o).reshape(3,4); o+=48; C=np.frombuffer(b,'<f4',256,o).reshape(64,4); o+=1024; V=np.frombuffer(b,"<f4",vr*4,o).reshape(vr,4); o+=vr*16
        el=[struct.unpack_from('<HHBBBB',b,o+8*j) for j in range(ne)]; o+=ne*8; s0=np.frombuffer(b,np.uint8,nv*st,o).reshape(nv,st); o+=nv*st; s1=np.frombuffer(b,np.uint8,nv*st1,o).reshape(nv,st1) if st1 else None; o+=nv*st1; ix=np.frombuffer(b,'<u2',n*3,o).reshape(n,3).astype(int)-mi; o+=n*6; A={}
        for s,of,ty,_,us,ui in el:
            if s==0xFF or ty==17 : continue
            S=s0 if s==0 else s1
            if S is None or ty not in TY: continue
            c,t=TY[ty]; z=c*np.dtype(t).itemsize; A[US.get(us,'u%d'%us)+(str(ui) if ui else '')]=(S[:,of:of+z].copy().view(t).reshape(nv,c),ty)
        M[i]=dict(n=n,nv=nv,st=st,st1=st1,vs=vh,ps=ph,leaf=leaf,D=D/100,T=T,R=R,W=W,C=C,V=V,el=el,A=A,ix=ix,s0=s0,s1=s1,src=H[12:16]+(mi,))
    return M,E
if __name__=='__main__':
    M,E=read(sys.argv[1]); print('сеток',len(M),'событий',len(E))
    for i,m in M.items(): print(i,'тр',m['n'],'верш',m['nv'],'шаг',m['st'],m['st1'],'vs %08x ps %08x'%(m['vs'],m['ps']),'листва' if m['leaf'] else 'ствол',['%08x'%t for t in m['T'] if t][:3],'%.0f м'%m['D'],'порог',m['R'][1],{k:v[1] for k,v in m['A'].items()})

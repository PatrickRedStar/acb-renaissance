"""Дизассемблер SM3 (нужное подмножество). dis.py файл"""
import sys,struct
OP={0:"nop",1:"mov",2:"add",3:"sub",4:"mad",5:"mul",6:"rcp",7:"rsq",8:"dp3",9:"dp4",10:"min",11:"max",12:"slt",13:"sge",14:"exp",15:"log",16:"lit",17:"dst",18:"lrp",19:"frc",20:"m4x4",21:"m4x3",22:"m3x4",23:"m3x3",24:"m3x2",25:"call",26:"callnz",27:"loop",28:"ret",29:"endloop",31:"dcl",32:"pow",33:"crs",35:"abs",36:"nrm",37:"sincos",38:"rep",39:"endrep",40:"if",41:"ifc",42:"else",43:"endif",44:"break",45:"breakc",46:"mova",47:"defb",48:"defi",0x41:"texkill",0x42:"texld",0x51:"def",0x58:"cmp",0x5A:"dp2add",0x5B:"dsx",0x5C:"dsy",0x5D:"texldd",0x5E:"setp",0x5F:"texldl",0x60:"breakp"}
RT="r v c a0 oRast oD o i oC oDepth s c2 c3 c4 b aL half misc L p".split()
def reg(v,dst):
    ty=(v>>28&7)|(v>>8&0x18); n=v&0x7FF; s=f"{RT[ty] if ty<len(RT) else ty}{n}"; X="xyzw"
    if dst: m=v>>16&15; s+="" if m==15 else "."+"".join(X[i] for i in range(4) if m>>i&1); md=v>>20&15; return s,("_sat" if md&1 else "")+("_pp" if md&2 else "")+("_cent" if md&4 else "")
    w="".join(X[v>>16+2*i&3] for i in range(4)); w="" if w=="xyzw" else "."+(w[0] if len(set(w))==1 else w); q=v>>24&15; s+=w
    return {0:s,1:"-"+s,11:f"|{s}|",12:f"-|{s}|",13:"!"+s}.get(q,f"?{q}({s})")
def dis(b):
    d=struct.unpack(f"<{len(b)//4}I",b); i=1; out=[]
    while i<len(d) and d[i]!=0xFFFF:
        t=d[i]; op=t&0xFFFF
        if op==0xFFFE: i+=1+(t>>16&0x7FFF); continue
        n=t>>24&15; a=d[i+1:i+1+n]; nm=OP.get(op,hex(op))
        if op==0x51: s=f"def {reg(a[0],1)[0]}, "+", ".join("%.6g"%struct.unpack("<f",struct.pack("<I",x)) for x in a[1:])
        elif op==31: s=f"dcl {a[0]&0xffffffff:x} {reg(a[1],1)[0]}"
        elif op in(40,41,45,38,27,26,25,28,29,39,42,43,44,0x60): s=nm+f"{'' if op not in(41,45) else '_'+str(t>>16&7)} "+", ".join(reg(x,0) for x in a)
        else: r,m=reg(a[0],1); s=f"{nm}{m} {r}, "+", ".join(reg(x,0) for x in a[1:]) if n else nm
        out.append((i,s)); i+=1+n
    return out
if __name__=="__main__":
    for i,s in dis(open(sys.argv[1],"rb").read()): print(i,s)

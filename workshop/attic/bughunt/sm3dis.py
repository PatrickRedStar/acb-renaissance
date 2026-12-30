import sys,struct
OPS={0:'nop',1:'mov',2:'add',3:'sub',4:'mad',5:'mul',6:'rcp',7:'rsq',8:'dp3',9:'dp4',10:'min',11:'max',12:'slt',13:'sge',14:'exp',15:'log',16:'lit',17:'dst',18:'lrp',19:'frc',20:'m4x4',21:'m4x3',22:'m3x4',23:'m3x3',24:'m3x2',25:'call',26:'callnz',27:'loop',28:'ret',29:'endloop',30:'label',31:'dcl',32:'pow',33:'crs',34:'sgn',35:'abs',36:'nrm',37:'sincos',38:'rep',39:'endrep',40:'if',41:'ifc',42:'else',43:'endif',44:'break',45:'breakc',46:'mova',47:'defb',48:'defi',65:'texkill',66:'texld',67:'texbem',81:'def',88:'cmp',89:'bem',90:'dp2add',91:'dsx',92:'dsy',93:'texldd',94:'setp',95:'texldl',96:'breakp'}
USE={0:'position',1:'blendweight',2:'blendindices',3:'normal',4:'psize',5:'texcoord',6:'tangent',7:'binormal',8:'tessfactor',9:'positiont',10:'color',11:'fog',12:'depth',13:'sample'}
def reg(t,ps):
    ty=(t>>28&7)|(t>>8&0x18); n=t&0x7ff
    names={0:'r',1:'v',2:'c',3:'a' if not ps else 't',4:'rast',5:'oD',6:'o',7:'I',8:'oC',9:'oDepth',10:'s',11:'c2_',12:'c3_',13:'c4_',14:'b',15:'aL',17:'misc',18:'label',19:'p'}
    return names.get(ty,'?%d_'%ty)+str(n)
def src(t,ps):
    sw=t>>16&255; s=''.join('xyzw'[sw>>(2*i)&3] for i in range(4)); m=t>>24&15
    r=reg(t,ps)
    if t&0x2000: r+='[rel]'
    if s!='xyzw': r+='.'+s
    return {0:'%s',1:'-%s',11:'abs(%s)',12:'-abs(%s)'}.get(m,'m%d(%%s)'%m)%r
def dst(t,ps):
    mk=t>>16&15; r=reg(t,ps)
    if mk!=15: r+='.'+''.join('xyzw'[i] for i in range(4) if mk>>i&1)
    if t>>20&1: r+='_sat'
    return r
def dis(a):
    ps=a[0]>>16==0xffff; out=[]; i=1
    while i<len(a) and a[i]!=0xffff:
        op=a[i]&0xffff
        if op==0xfffe: i+=1+(a[i]>>16&0x7fff); continue
        l=a[i]>>24&15; w=a[i+1:i+1+l]; name=OPS.get(op,'op%x'%op)
        if op==31:
            u=w[0]; d=w[1]; ty=(d>>28&7)|(d>>8&0x18)
            if ty==10: s='dcl_%s %s'%({2:'2d',3:'cube',4:'volume'}.get(u>>27&15,'?'),reg(d,ps))
            else: s='dcl_%s%d %s'%(USE.get(u&31,'?'),u>>16&15,dst(d,ps))
        elif op==81: s='def %s, %s'%(reg(w[0],ps),', '.join('%g'%struct.unpack('f',struct.pack('I',x))[0] for x in w[1:]))
        elif op in(47,48): s='%s %s, %s'%(name,reg(w[0],ps),w[1:])
        elif op in(40,41,38,27,65,25,26,44,45,42,43,39,29,28) : s=name+' '+', '.join(src(x,ps) for x in w) if op!=65 else 'texkill '+dst(w[0],ps)
        else: s='%s %s'%(name,dst(w[0],ps))+''.join(', '+src(x,ps) for x in w[1:])
        out.append('%4d: %s'%(i,s)); i+=1+l
    return out
if __name__=='__main__':
    b=open(sys.argv[1],'rb').read(); a=struct.unpack('%dI'%(len(b)//4),b[:len(b)//4*4])
    print('\n'.join(dis(a)))

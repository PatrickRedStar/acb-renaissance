"""drawlist.py [снимок.jpg] — список рисований последнего кадра игры рядом со снимком (снимок.draws.gz): №, треугольники, d: кадр, время в тактах, вид вызова (младший байт: 0 DIP, 1 DP, 2 DIPUP, 3 DPUP), шейдеры, состояния, картинки. Только чтение, около мегабайта, раз на снимок.
drawlist.py show снимок.draws.gz [ключ|ps] — напечатать, по желанию только строки с этим словом"""
import struct,os,sys,gzip
G=(os.environ.get('ACB_GAME') or os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))+'/acbw.bin'; ND=262144; oF=4096; oD=oF+4096*256; oM=oD+ND*32
def take(out):
    F=open(G,'rb',0); rd=lambda o,n:(F.seek(o),F.read(n))[1]; last=struct.unpack('<5I',rd(0,20))[4]
    for fr in range(last-1,last-9,-1):
        f=struct.unpack('<64I',rd(oF+(fr&4095)*256,256))
        if f[0]==fr and f[63]==fr and f[15]>300: break
    else: print('кадра нет'); return
    M={}; o=['кадр %d рисований %d'%(fr,f[15])]
    for i in range(f[15]):
        d=struct.unpack('<8I',rd(oD+((f[14]+i)&(ND-1))*32,32))
        if d[0]!=f[14]+i: break
        if d[2] not in M: M[d[2]]=struct.unpack('<32I',rd(oM+(d[2]&65535)*128,128))
        q=M[d[2]]
        if q[0]==d[2]: o.append('%d тр %d d %s ps %08x vs %08x RT %x %dx%d сост %s текст %s'%(i,d[4],'%x %d %x'%(d[1],d[3],d[5]),q[2],q[1],q[3],q[5],q[6],' '.join('%x'%x for x in q[7:11]),' '.join('%x'%x for x in q[11:27])))
    with gzip.open(out,'wt') as z: z.write('\n'.join(o))
    print(o[0],'записано строк',len(o)-1)
if sys.argv[1]=='show': print('\n'.join(l for l in gzip.open(sys.argv[2],'rt').read().split('\n') if len(sys.argv)<4 or sys.argv[3] in l))
else: os.nice(10); take(sys.argv[1].rsplit('.',1)[0]+'.draws.gz')

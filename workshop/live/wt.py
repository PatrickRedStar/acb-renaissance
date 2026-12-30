"""wt.py: двухслойные шейдеры игры: как считается вес второго слоя"""
import struct,sys,os,glob,re,subprocess as sp,collections
G=(os.environ.get('ACB_GAME') or os.path.expanduser('~/.local/share/Steam/steamapps/common/Assassins Creed Brotherhood'))+'/gfx_sh'; C=collections.Counter(); ex={}
for f in sorted(glob.glob(G+'/*.ps')):
    b=open(f,'rb').read()
    if struct.pack('<I',0xA0000081) not in b and b'\x81\x00' not in b: continue
    r=sp.run(['vkd3d-compiler','-x','d3dbc','-b','d3d-asm',f],capture_output=True,text=True)
    t=[l.strip() for l in r.stdout.splitlines()]
    if not any('c129' in l for l in t) or not any(re.match(r'texld r\d+, .*, s3',l) for l in t): continue
    k=[i for i,l in enumerate(t) if 'c129' in l or 'c130' in l]; a=max(0,min(k)-8); part=t[a:max(k)+4]; sig=tuple(re.sub(r'\br\d+','r',l) for l in part if 'c12' in l or 'c13' in l or re.search(r'\bv\d',l)); C[sig]+=1; ex.setdefault(sig,(os.path.basename(f),part,[l for l in t if l.startswith('dcl')]))
print(len(C),sum(C.values()))
for s,n in C.most_common(6):
    print('=====',n,ex[s][0]); print('\n'.join(ex[s][2][:9])); print('--'); print('\n'.join(ex[s][1][:26]))

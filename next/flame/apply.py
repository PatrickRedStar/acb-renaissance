"""Respect sheet alpha in additively blended flames. Recompiles only FireP and FireQ.

Two DXT5 flame sheets keep solid orange under fully transparent texels. The
ONE/ONE branch ignored alpha, so each particle showed as an orange rectangle."""
from pathlib import Path
import re, struct, subprocess

OLD='op *= J.w > 1.5 ? c.w*m.w : 1;'
NEW='op *= J.w > 1.5 ? c.w*m.w : c.w;'


def compile_ps(source, define=''):
    raw=subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main','-o','-'],
        input=(define+source).encode(),stdout=subprocess.PIPE,timeout=15,check=True).stdout
    return struct.unpack('<%dI'%(len(raw)//4),raw)


def patched(ao):
    common,fire=(ao/'common.hlsl').read_text(),(ao/'fire.hlsl').read_text()
    if fire.count(OLD)!=1:
        raise ValueError('Unexpected flame shader')
    return common+fire,common+fire.replace(OLD,NEW)


def apply(g):
    header=g/'ao_sh.h'
    text=header.read_text()
    before,after=patched(g/'ao')
    for name,define in (('FireP',''),('FireQ','#define NOSOFT \n')):
        line=re.compile(r'static const DWORD '+name+r'\[\] = \{([^}]*)\};')
        found=line.findall(text)
        if len(found)!=1 or tuple(int(x,16) for x in found[0].split(','))!=compile_ps(before,define):
            raise ValueError('Flame bytecode does not match its source: '+name)
        words=', '.join('0x%08x'%w for w in compile_ps(after,define))
        text=line.sub('static const DWORD '+name+'[] = { '+words+' };',text)
    header.write_text(text)

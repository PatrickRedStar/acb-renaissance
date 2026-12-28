"""Respect sheet alpha in additively blended flames, leave unknown blends to the game. Recompiles only FireP and FireQ.

Two DXT5 flame sheets keep solid orange under fully transparent texels. The
ONE/ONE branch ignored alpha, so each particle showed as an orange rectangle."""
from pathlib import Path
import re, shutil, struct, subprocess

OLD='op *= J.w > 1.5 ? c.w*m.w : 1;'
NEW='op *= J.w > 1.5 ? c.w*m.w : c.w;'

HEAD='static int fire(Dev *d, int f, INT b,'
STATE='int add = db != D3DBLEND_ONE ? 0 : sb == D3DBLEND_ONE ? 1 : sb == D3DBLEND_SRCALPHA ? 2 : 0;'
ASK=('DWORD on = 0, op = 1; IDirect3DDevice9_GetRenderState(d, D3DRS_ALPHABLENDENABLE, &on); IDirect3DDevice9_GetRenderState(d, D3DRS_BLENDOP, &op); int add = flameBlend(on, op, sb, db);\n'
     '    if (add < 0) { static DWORD said[8]; static int ns; DWORD y = op << 16 | sb << 8 | db; int i = 0; while (i < ns && said[i] != y) i++; if (i == ns && ns < 8) { said[ns++] = y; Log("FLAME game op=%d src=%d dst=%d sheet=%08x", op, sb, db, FK[f].k); } return 0; }\n   ')


def compile_ps(source, define=''):
    raw=subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main','-o','-'],
        input=(define+source).encode(),stdout=subprocess.PIPE,timeout=15,check=True).stdout
    return struct.unpack('<%dI'%(len(raw)//4),raw)


def patched(ao):
    common,fire=(ao/'common.hlsl').read_text(),(ao/'fire.hlsl').read_text()
    if fire.count(OLD)!=1:
        raise ValueError('Unexpected flame shader')
    return common+fire,common+fire.replace(OLD,NEW)


def asked(fire):
    if fire.count(HEAD)!=1 or fire.count(STATE)!=1:
        raise ValueError('Unexpected flame draw')
    return fire.replace(HEAD,'#include "flame_blend.h"\n'+HEAD).replace(STATE,ASK)


def apply(g):
    fire=g/'fire.h'; fire.write_text(asked(fire.read_text()))
    shutil.copyfile(Path(__file__).with_name('blend.h'),g/'flame_blend.h')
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

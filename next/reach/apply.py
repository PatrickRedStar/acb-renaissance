"""A reflection in the river as tall as the thing itself. Repairs wet.hlsl for the river (WetP).

A ray counted as a hit up to 35 cm and one and a half steps behind a surface. The arm of the swimming hero is 10 cm thick:
rays that had passed behind it still took its colour, and a block of streaks as tall as half a metre hung under the arm.
Near the camera a ray now hits only a surface it was in front of one step before; how far behind an upright surface one
step can bring it follows from its way over the ground, because the depth of a camera that looks down does not grow. From 5 to 11 m this gives way to the old
rule, which keeps the crowns of trees whole: a ray that goes in under a crown cannot see what is there."""
from pathlib import Path
import re, struct, subprocess
EDITS=[('fs = max(1, L*.05), t = ','fs = max(1, L*.05), rh = length(R.xy), lh = length(P.xy - Ey.xy) + .1, t = '),
       ('d < .35 + (t - o)*1.6 ?','d < lerp(.03 + .01*s.z + (t - o)*1.1*max(D.z, rh*s.z/(lh + rh*t)), .35 + (t - o)*1.6, saturate((s.z - 5)/6)) ?')]


def compile_ps(source):
    raw=subprocess.run(['vkd3d-compiler','-x','hlsl','-b','d3dbc','-p','ps_3_0','-e','main','-o','-'],
        input=source.encode(),stdout=subprocess.PIPE,timeout=60,check=True).stdout
    return struct.unpack('<%dI'%(len(raw)//4),raw)


def programs(ao):
    common,wet=(ao/'common.hlsl').read_text(),(ao/'wet.hlsl').read_text()
    new=wet
    for a,b in EDITS:
        if new.count(a)!=1: raise ValueError('Unknown integration point: '+a)
        new=new.replace(a,b)
    return compile_ps(common+wet),compile_ps(common+new)


def apply(g):
    header=g/'ao_sh.h'; text=header.read_text(); line=re.compile(r'static const DWORD WetP\[\] = \{([^}]*)\};'); found=line.findall(text); old,new=programs(g/'ao')
    if len(found)!=1 or tuple(int(x,16) for x in found[0].strip().rstrip(',').split(','))!=old: raise ValueError('River reflection bytecode does not match its source')
    header.write_text(line.sub('static const DWORD WetP[] = { '+', '.join('0x%08x'%w for w in new)+' };',text))

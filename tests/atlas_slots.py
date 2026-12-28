"""Verify slot reads in the owner's archived SM3 programs without exporting bytecode."""
from collections import Counter
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys
import numpy as np
HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE),str(HERE.parent/'tools')]
from test_lineage import fnv
from material_bundle import read,require,sha
from check_material_pack import layout,decode
from atlas_rules import PAIRS


def trace(lines):
    require(lines[0]=='ps_3_0','Expected SM3 pixel program')
    reads=[[],[]]
    for i,line in enumerate(lines):
        if line.startswith('texld') and re.search(r', s[01]\b',line):
            m=re.fullmatch(r'texld (r\d+)\.xyzw, ([vr]\d+)\.xyzw, s([01])',line)
            require(m and i+1<len(lines),'Unexpected sampling path')
            reads[int(m[3])].append((i,m[1],m[2]))
    need,colour=reads
    require(len(colour)==1 and len(need) in (1,2),'Different read count')
    j,c,uv=colour[0]
    require(lines[j+1].startswith((f'mul {c}.xyzw, {c}.xyzw, ',f'mul {c}.xyz, {c}.xyzw, ')),
            'Unverified colour use')
    i,n,v=need[-1]
    require(i+2<len(lines) and i<j,'Unexpected normal path')
    if len(need)==1:
        require(lines[i+1]==f'mul {n}.x, {n}.w, {n}.x','Unverified normal unpack')
        require(re.match(r'add r\d+\.(?:xy|zw), '+n+r'\.xy(?:xy|zw), ',lines[i+2]),'Missing green')
        require(uv==v,'Unexpected coordinate register')
        return 'single_input' if uv.startswith('v') else 'single_temporary'
    _,m,_=need[0]
    blend=re.fullmatch(r'lrp (r\d+)\.yzw, c\d+\.[xyzw], '+n+r'\.xxyw, '+m+r'\.xxyw',lines[i+1])
    require(blend is not None,'Unverified two-sample blend')
    b=blend[1]
    require(lines[i+2]==f'mul {b}.x, {b}.w, {b}.y','Unexpected blend unpack')
    require(i+3<len(lines) and re.match(r'add r\d+\.(?:xy|zw), '+b+r'\.x(?:yxz|zzw), ',lines[i+3]),
            'Missing blended green')
    return 'dual_blend'


def constant_axis(path):
    # The single-sample test uses A or R. It agrees with the product R*A
    # only when the unused channel is exactly one after BC decoding.
    with path.open('rb') as f:
        tag,levels=layout(f.read(20))
        ag=tag=='DXT5'
        pixels=nonunit=0
        for w,h,size in levels:
            raw=f.read(size)
            require(len(raw)==size,'Truncated map')
            p=decode(raw,max(4,w),max(4,h),3 if ag else 1)[:h,:w,0 if ag else 3]
            nonunit+=int((p!=255).sum())
            pixels+=int(p.size)
        require(not f.read(1),'Trailing map data')
    return dict(packing='AG' if ag else 'RG',pixels=pixels,nonunit=nonunit)


def check(folder,archive,shaders):
    calls=read(archive)
    files=read(folder/'trial/pack.json')['files']
    modes={}
    out=dict(archive=sha(archive),pairs={})
    totals=Counter()
    for key,(n,_) in PAIRS.items():
        row=calls['pairs'][key]
        counts=Counter()
        for pair,count in row['ps_vs_calls'].items():
            ps=pair.split('/')[0]
            require(re.fullmatch('[a-f0-9]{8}',ps),'Invalid shader key')
            if ps=='00000000':
                counts['unknown']+=count
                continue
            if ps not in modes:
                path=shaders/(ps+'.ps')
                require(path.is_file() and not path.is_symlink() and 4<=path.stat().st_size<=65536,'Missing local PS')
                raw=path.read_bytes()
                require(fnv(raw)==ps,'Unexpected PS hash')
                result=subprocess.run(['vkd3d-compiler','-x','d3dbc','-b','d3d-asm'],
                    input=raw,stdout=subprocess.PIPE,check=True,timeout=10)
                modes[ps]=trace(result.stdout.decode().splitlines())
            counts[modes[ps]]+=count
        require(sum(counts.values())==row['calls'],'Missing call counts')
        totals.update(counts)
        name=n+'.tex'
        pack={}
        for d,k in [('gfx_hd','source'),('gfx_r01','result')]:
            path=folder/'matrix/batch-01'/d/name
            require(sha(path)==files[name][k],'Different atlas map')
            pack[k]=constant_axis(path)
        out['pairs'][key]=dict(counts=dict(counts),normal=pack)
    return dict(out,programs=modes,totals=dict(totals))


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    for k in ('folder','archive','shaders'):
        cli.add_argument(k,type=Path)
    opt=cli.parse_args()
    print(json.dumps(check(opt.folder,opt.archive,opt.shaders),indent=2))

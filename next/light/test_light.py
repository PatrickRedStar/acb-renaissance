#!/usr/bin/env python3
"""CPU-only checks. No renderer, GPU, game content or Python packages required."""
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT))
from apply import compile_hlsl, post_guard

def check_post(folder):
    # Keep the actual entry, dispatch and cleanup paths. Omit the unrelated
    # shader bodies and optional image dump blocks between them.
    for version in ('gfx','y8'):
        source=ROOT.parents[1]/'upstream'/version
        ao=(source/'ao.h').read_text()
        light=(source/'light.h').read_text()
        changed,fn=post_guard(ao,light)
        assert 'D3DFORMAT f, int *postError)' in fn
        body=changed[changed.index('    int b0=busy;'):].split('out: if (rt0)')[0]
        fixture=body[:body.index('if (postError) goto wfAbort;')+len('if (postError) goto wfAbort;')]
        fixture+='\n'+body[body.index('light(d, dst, e.Format, &postError);'):body.index('taa(d, dst);')+len('taa(d, dst);')]
        fixture+='\n'+body[body.index('clar(d, dst);'):body.index('    busy = b0;')+len('    busy = b0;')]
        fixture+='\n'+body[body.index('    goto wfUnbind;'):]
        (folder/'post_fixture.inc').write_text(fixture)
        binary=folder/'post-test'
        subprocess.run(['clang','-std=c11','-O1','-fsanitize=address,undefined',
                        '-fno-sanitize-recover=all','-I',str(folder),str(ROOT/'test_post.c'),
                        '-o',str(binary)],timeout=20,check=True)
        subprocess.run([str(binary)],timeout=10,check=True)
        try:
            post_guard(ao.replace('aoZf = frameNo;', 'aoZf = 0;'),light)
        except ValueError:
            pass
        else:
            raise AssertionError('Changed transfer sequence must be reviewed')


def decode(header, name):
    data=header.split(name+'[] = {')[1].split('};')[0]
    words=[int(s,16) for s in re.findall('0x[0-9a-f]{8}',data)]
    return subprocess.check_output(
        ['vkd3d-compiler','-x','d3dbc','-b','d3d-asm','-o','-'],
        input=struct.pack('<%dI'%len(words),*words),timeout=10).decode().splitlines()


def execute(program, inputs, sample=None):
    """Evaluate only the straight-line SM3 instructions emitted for waft.hlsl."""
    reg=dict(inputs)
    def src(s):
        key,_,sw=s.lstrip('-').partition('.')
        sign=-1 if s.startswith('-') else 1
        indices=[('xyzw').index(c) for c in sw]
        indices=(indices*4)[:4] or list(range(4))
        return [sign*reg[key][j] for j in indices]
    for line in program[1:]:
        if not line or line.startswith('dcl'): continue
        if line.startswith('def '):
            key,values=line[4:].split(' = ')
            reg[key]=[float(x) for x in values.split(',')]
            continue
        op,params=line.split(' ',1)
        dest,*args=params.split(', ')
        name,_,mask=dest.partition('.')
        a=src(args[0])
        sat=op.endswith('_sat')
        op=op.removesuffix('_sat')
        if op=='mov': result=a
        elif op=='texldl':
            assert args[1]=='s0'
            result=[sample(a[0],a[1])]*4
        elif op=='rcp':
            result=[1/a[0]]*4
        else:
            b=src(args[1])
            if op=='add': result=[x+y for x,y in zip(a,b)]
            elif op=='mul': result=[x*y for x,y in zip(a,b)]
            elif op=='max': result=[max(x,y) for x,y in zip(a,b)]
            elif op=='min': result=[min(x,y) for x,y in zip(a,b)]
            elif op=='dp2add': result=[a[0]*b[0]+a[1]*b[1]+src(args[2])[0]]*4
            else: raise ValueError(f'Unsupported instruction {line}')
        r=reg.setdefault(name,[0.]*4)
        for component in mask or 'xyzw':
            i='xyzw'.index(component)
            r[i]=min(1,max(0,result[i])) if sat else result[i]
    return reg


def main():
    if not __debug__: raise RuntimeError('Run without -O')
    with tempfile.TemporaryDirectory(dir=ROOT) as folder:
        check_post(Path(folder))
        exe=Path(folder)/'cpu-test'
        subprocess.run(['clang','-std=c11','-O1','-g','-fsanitize=address,undefined',
                        '-fno-sanitize-recover=all',str(ROOT/'test_light.c'),'-lm','-o',str(exe)],
                       timeout=20,check=True)
        subprocess.run([str(exe)],cwd=folder,timeout=10,check=True)
    header=(ROOT/'waft_code.h').read_text()
    assert compile_hlsl()==header, 'Recompiled bytecode does not match the shipped headers'
    vs=decode(header,'WfVertexCode')
    ps=decode(header,'WfPixelCode')
    value=execute(vs,{'v0':[.12,.25,6,.22],'v1':[-1,1,0,0]})
    assert value['o0']==[.12,.25,0,1] and value['o1']==[-1,1,6,.22]
    def pixel(front=9,source=9,u=0,v=0,z=6,power=.22):
        taps=[]
        def depth(x,y):
            taps.append((x,y))
            d=front if x>.7 else source
            return 1-.1/d
        result=execute(ps,{
            'c0':[1,-.1,0,0], 'c1':[.8,.45,1/640,1/360],
            'c4':[.5,.5,.015,.025], 'c5':[1,.65,.3,6],
            'v0':[u,v,z,power], 'vPos':[480,90,0,0]},depth)['oC0']
        assert len(taps)==5 and len(set(taps))==5
        assert abs(taps[-1][0]-480.5/640)<1e-6 and abs(taps[-1][1]-90.5/360)<1e-6
        return result
    clear=pixel()
    assert abs(clear[0]-.22)<1e-5 and clear[0]>clear[1]>clear[2]>0 and clear[3]==0
    ember=pixel(power=-.22)
    assert abs(ember[0]-clear[0])<1e-5 and ember[0]>ember[1]>ember[2]>0 and ember[3]==0
    assert ember[1]>clear[1] and ember[2]>clear[2]
    assert pixel(power=-.22,source=2)==pixel(power=-.22,front=2)==[0]*4
    assert pixel(front=3)==pixel(source=2)==pixel(u=1)==[0]*4
    assert clear[0]>pixel(front=6.05)[0]>0
    assert clear[0]>pixel(u=.25)[0]>pixel(u=.75)[0]>0
    print('SM3 CPU checks passed. Clear, blocked emitter, foreground occlusion, soft edge, alpha.')


if __name__=='__main__':
    main()

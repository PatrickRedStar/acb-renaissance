#!/usr/bin/env python3
"""Exercise the two release DLLs against a private D3D9 triangle stream."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

HERE=Path(__file__).resolve().parent
ROOT=HERE.parent
sys.path[:0]=[str(HERE),str(ROOT/'tools')]
import overlay_trial as trial
import gap_report
import compare_frames
import map_times
from pack_matrix import wait_idle

def require(ok,why):
    if not ok:
        raise ValueError(why)

def sha(path):
    require(not path.is_symlink() and path.is_file(),'Not a regular file')
    with path.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()

def validate_log(lab):
    log=(lab/'gfx_log.txt').read_bytes().decode('utf-8','replace')
    require('ACBW v1 run ' in log,'Telemetry not initialized')
    require(re.search(r'gfx_roma01\.dll:\s*[0-9a-fA-F]+,\s*Attach\s+(?=[0-9a-fA-F]*[1-9a-fA-F])[0-9a-fA-F]+',log),
            'Missing module entry point')
    require('STONE code=0 ' in log,'Missing relief initialization')
    require((lab/'acbw.bin').stat().st_size==18092032,'Wrong ring size')
    with (lab/'acbw.bin').open('rb') as f:
        engine=struct.unpack('<16I',f.read(64))
    mesh=lab/'acbw-mesh.bin'
    require(mesh.is_file() and not mesh.is_symlink() and mesh.stat().st_size==4097*64,'Missing mesh clock')
    with mesh.open('rb') as f:
        ring=struct.unpack('<16I',f.read(64))
    require(ring[:6]==(0x314d4253,1,engine[2],engine[3],0,engine[11]) and all(ring[i] for i in [2,3,5]),
            'Clock mismatch or spurious mesh in triangle test')
    lines=(lab/'gap-test.txt').read_text(encoding='ascii').splitlines()
    require(lines and lines[-1].startswith('PASS') and not any('FAIL' in x for x in lines),'Incomplete device run')

def map_inputs(lab):
    # Exercise the actual attach-time loader with two local synthetics, a
    # rejected header and one missing file. No commercial content is read.
    hd=lab/'gfx_hd'
    hd.mkdir(mode=0o700)
    m=struct.pack('<4s4I',b'HD01',512,512,50,10)
    n=struct.pack('<4sII4sI',b'HD01',256,256,b'DXT1',9)
    (hd/'h_63a77228.tex').write_bytes(m+bytes(sum((512>>i)**2 for i in range(10))))
    (hd/'h_584b42e4.tex').write_bytes(n+bytes(8*sum(max(1,64>>i)**2 for i in range(9))))
    (hd/'h_6b26fbfc.tex').write_bytes(bytes(104))

def verify_maps(lab,frames):
    path=lab/'acbw-map.bin'
    (run,hz,last),data=map_times._snapshot(path)
    with (lab/'acbw.bin').open('rb') as f:
        engine=struct.unpack('<16I',f.read(64))
    require((run,hz,struct.unpack_from('<I',data,20)[0])==(engine[2],engine[3],engine[11]),
            'Mismatched map-load clock')
    stats=map_times.report(path,frames)
    rows=[struct.unpack_from('<16I',data,64*(i+1)) for i in range(1,last+1)]
    expected=[(0x63a77228,0),(0x584b42e4,0),(0x6b26fbfc,3),(0xf7a68476,1)]
    probes=[r for r in rows if r[4]==ord('h')]
    require(not stats['partial'] and [(r[3],r[13]) for r in probes]==expected,
            'Unexpected HD01 load results')
    for r in probes:
        size=(lab/'gfx_hd'/f'h_{r[3]:08x}.tex').stat().st_size if r[13]!=1 else 0
        require(r[5]==size and r[14]>=sum(r[6:13]),'Invalid byte count or time')
        if not r[13]:
            require(all(r[6:11]),'Missing open, read, create, lock or copy time')
        else:
            require(not any(r[8:12]),'Texture operations on rejected input')
    return dict(clock_matched=True,loads=len(probes),bytes=[r[5] for r in probes],
                results=[r[13] for r in probes],total_ms=[round(r[14]*1000/hz,6) for r in probes],
                phases_ms={key:round(sum(r[i+6] for r in probes)*1000/hz,6)
                           for i,key in enumerate(map_times.PHASES[:-1])})

def prepare(bundle,folder):
    require(not os.path.lexists(folder),'Use a new private folder')
    src=bundle.resolve(strict=True)
    target=folder.resolve()
    require(not any(target.is_relative_to(p) for p in (src,ROOT)) and
            not any(os.path.lexists(p/'.git') for p in (target,*target.parents)),
            'Use a private working folder outside the package and repository')
    package=trial.Bundle(src,True)
    target.mkdir(mode=0o700,parents=True,exist_ok=False)
    lab=target/'fixture'
    lab.mkdir(mode=0o700)
    for name in ('d3d9.dll','gfx_roma01.dll'):
        shutil.copyfile(package.dist/name,lab/name)
        require(sha(lab/name)==package.hashes[name],'DLL changed in transit')
    (lab/'gfx_auto.txt').write_bytes(b'gfx_roma01.dll')
    for name in ('run.sh','launch.sh'):
        shutil.copyfile(HERE/name,lab/name)
        require(sha(lab/name)==sha(HERE/name),'Launcher changed')
    source=HERE/'gap_gpu.c'
    before=sha(source)
    subprocess.run(['i686-w64-mingw32-gcc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                    '-static-libgcc',str(source),'-o','gap.exe','-ld3d9','-luser32','-lm'],
                    cwd=lab,check=True)
    buf=(lab/'gap.exe').read_bytes()
    pe=struct.unpack_from('<I',buf,60)[0]
    require(buf[:2]==b'MZ' and buf[pe:pe+6]==b'PE\0\0\x4c\x01' and before==sha(source),
            'Unexpected build result')
    map_inputs(lab)
    manifest={str(p.relative_to(lab)):sha(p) for p in lab.rglob('*') if p.is_file()}
    with (target/'inputs.json').open('x') as out:
        json.dump({'source':before,'files':manifest},out,indent=2)
    return lab,manifest

def run(bundle,folder,gpu):
    if gpu:
        require(os.environ.get('ACB_GAP_GUARD')=='active','Use tools/pack_guard.py gaps')
    lab,hashes=prepare(bundle,folder)
    if not gpu:
        print('Fresh 32-bit test and both release DLLs verified. No device launched.')
        return 0
    wait_idle()
    require({str(p.relative_to(lab)):sha(p) for p in lab.rglob('*') if p.is_file()}==hashes,'Changed inputs')
    with (lab.parent/'run.log').open('xb') as f:
        rc=subprocess.run(['bash','run.sh','gap.exe'],cwd=lab,stdout=f,stderr=subprocess.STDOUT).returncode
    if rc:
        return rc
    for name,h in hashes.items():
        require(sha(lab/name)==h,'Changed fixture input')
    validate_log(lab)
    out=lab.parent/'archive'
    gap_report.report(lab,out)
    result=json.loads((out/'summary.json').read_text())
    split=compare_frames.read_archive(out/'engine-frames.csv','test')['segments']
    require([s['module'] for s in split]==[None,'gfx_roma01.dll'],'Unexpected activation')
    ranges=[dict(module=s['module'],**s['frame_ranges']) for s in split]
    require(ranges[1]['after_30']['gt50']>=2,'Missing steady-state pauses')
    payload=dict(proxy_sha256=hashes['d3d9.dll'],module_sha256=hashes['gfx_roma01.dll'],
                 fixture_sha256=hashes['gap.exe'],telemetry=result,frame_ranges=ranges,
                 mesh_clock_matched=True,unrelated_mesh_rows=0,
                 maps=verify_maps(lab,out/'engine-frames.csv'))
    with (lab.parent/'verified.json').open('x') as f:
        json.dump(payload,f,indent=2)
    print(json.dumps(result))
    return 0

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('bundle',type=Path)
    cli.add_argument('out',type=Path)
    cli.add_argument('--run',action='store_true')
    args=cli.parse_args()
    sys.exit(run(args.bundle,args.out,args.run))

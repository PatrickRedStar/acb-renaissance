#!/usr/bin/env python3
"""Exercise the real proxy and plugin with procedural HD01 assets only."""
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
import zlib

HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE),str(HERE.parent/'tools'),str(HERE.parent/'diagnostics')]
import overlay_trial
import stream_times
from map_archive import MapFrameArchive
from pack_matrix import wait_idle

FILES=('d3d9.dll','gfx_roma01.dll','run.sh','launch.sh')
BC1,BC3,ARGB=0x31545844,0x35545844,21
# Keys are deliberately outside any application asset lists. Nothing is
# matched by a precomputed CRC. The index is built from the synthetic bytes.
RED,GREEN,BLUE,WHITE=0xf800,0x07e0,0x001f,0xffff
CYAN,MAGENTA,YELLOW=GREEN|BLUE,RED|BLUE,RED|GREEN

def must(ok,message):
    if not ok:
        raise ValueError(message)

def sha(path):
    must(path.is_file() and not path.is_symlink(),'Expected a regular file')
    return hashlib.sha256(path.read_bytes()).hexdigest()

def unit(fmt,color):
    if fmt==ARGB:
        return struct.pack('<I',color)
    colors=struct.pack('<HHI',color,0,0)
    return colors if fmt==BC1 else b'\xff'+bytes(7)+colors

def texture(size,fmt,colors):
    levels=size.bit_length()
    buf=bytearray(struct.pack('<5I',0x31304448,size,size,fmt,levels))
    for level in range(levels):
        side=max(1,(size>>level) // (1 if fmt==ARGB else 4))
        for half in [0,1]:
            a,b=(unit(fmt,c) for c in colors[2*half:2*half+2])
            row=a*(side//2)+b*(side-side//2)
            buf.extend(row*(side//2 if not half else side-side//2))
    return bytes(buf)

def assets(folder,bulk=False):
    hd,overlay=folder/'gfx_hd',folder/'gfx_r01'
    hd.mkdir(mode=0o700)
    overlay.mkdir(mode=0o700)
    entries=[]
    fixtures=[
        (0x7300a001,BC1,128,RED,512,[GREEN]*4,512,[BLUE,YELLOW,CYAN,MAGENTA]),
        (0x7300a002,BC3,64,MAGENTA,512,[YELLOW,CYAN,RED,GREEN],256,[BLUE]*4),
        (0x7300a003,ARGB,64,0xff134975,256,[0xff146db3,0xff742a61,0xff9a3142,0xff18b562],0,None),
    ]
    for key,fmt,size,color,side,base,other,alt in fixtures:
        block=unit(fmt,color)
        edge=size if fmt==ARGB else size//4
        must(len(block)*edge==256,'Incorrect source pitch')
        crc=zlib.crc32(block*edge**2)
        entries.append((crc,key))
        name=f'{key:08x}.tex'
        (hd/name).write_bytes(texture(side,fmt,base))
        if other:
            (overlay/name).write_bytes(texture(other,fmt,alt))
    for i,(fill,hd_rgb) in enumerate(((0xff950102,0xb23224),(0xff029503,0x33bb51),
                                   (0xff030495,0x4455cc),(0xff130405,0),
                                   (0xff140406,0),(0xff150407,0x3399cc)),1):
        key=0x7300b000+i
        entries.append((zlib.crc32(unit(ARGB,fill)*4096),key))
        data=texture(128,ARGB,[0xff000000|hd_rgb]*4)
        (hd/f'{key:08x}.tex').write_bytes(data[:-1] if i==5 else data)
    if bulk:
        (folder/'stream-bulk').touch()
        for i,fill in enumerate((GREEN,BLUE,RED,CYAN,WHITE,YELLOW),1):
            key=0x7300c000+i
            entries.append((zlib.crc32(unit(BC3,fill)*256),key))
            side=4096 if i in (2,6) else 2048
            (hd/f'{key:08x}.tex').write_bytes(texture(side,BC3,[BLUE,YELLOW,CYAN,MAGENTA]))
    sigs={sig for sig,key in entries}
    must(len(sigs)==len(entries) and zlib.crc32(unit(ARGB,0xff7c2053)*4096) not in sigs,'Index collision')
    (hd/'index.bin').write_bytes(b''.join(struct.pack('<II',*row) for row in sorted(entries)))
    (folder/'gfx_auto.txt').write_bytes(b'gfx_roma01.dll')

def prepare(out,bundle,mode):
    source=HERE/'stream_gpu.c'
    before_sha=sha(source)
    must(not os.path.lexists(out) and not out.resolve().is_relative_to(bundle.resolve())
         and not any(os.path.lexists(p/'.git') or (p/'ACBSP.exe').exists()
                     for p in out.resolve().parents),'Use a new private directory')
    package=overlay_trial.Bundle(bundle.resolve(strict=True),True)
    out.mkdir(mode=0o700,parents=True,exist_ok=False)
    folder=(out/'fixture').resolve()
    folder.mkdir(mode=0o700)
    for name in FILES:
        if name.endswith('.dll'):
            src,expected=package.dist/name,package.hashes[name]
        else:
            src,expected=HERE/name,sha(HERE/name)
        shutil.copyfile(src,folder/name)
        must(sha(folder/name)==expected,'Input changed during copy')
    assets(folder,mode.startswith('bulk'))
    if mode=='disabled':
        (folder/'acbw-stream.off').touch()
    if mode=='nogpu':
        (folder/'acbw.nogpu').touch()
    if mode=='stream-cpu':
        (folder/'acbw-stream.nogpu').touch()
        # Existing SBT1 file may be reused. No old rows should survive.
        (folder/'acbw-stream.bin').write_bytes(struct.pack('<II',0x31544253,1)+b'X'*524408)
    if mode=='collision':
        (folder/'acbw-stream.bin').write_bytes(b'unknown!'+bytes(524408))
    subprocess.run(['i686-w64-mingw32-gcc','-std=c11','-O2','-Wall','-Wextra','-Werror',
                    '-static-libgcc','-Wl,--no-insert-timestamp',source,'-o','stream.exe','-ld3d9','-luser32'],
                   cwd=folder,check=True,env={**os.environ,'TMPDIR':str(folder),'TMP':str(folder),'TEMP':str(folder)})
    before={str(p.relative_to(folder)):sha(p) for p in folder.rglob('*') if p.is_file()}
    (out/'inputs.json').write_text(json.dumps({'files':before,'source':sha(source)},indent=2)+'\n')
    must(before_sha==sha(source),'Source changed during build')
    return folder,before

def check(out,mode):
    lab=out/'fixture'
    before=json.loads((out/'inputs.json').read_text())['files']
    must(all(x in before for x in FILES),'No release DLLs')
    for name,value in before.items():
        if mode=='stream-cpu' and name=='acbw-stream.bin':
            continue
        must(sha(lab/name)==value,'Changed fixture input '+name)
    log=(lab/'gfx_log.txt').read_text(encoding='utf8',errors='replace')
    for event in ('ACBW v1 run ','R01 overlay=1','R01 loaded=7300a001','R01 fallback=7300a002'):
        must(event in log,'Missing '+event)
    lines=(lab/'stream-test.txt').read_text(encoding='ascii').splitlines()
    must(len(lines)==4 and re.fullmatch(r'PASS frames=\d+ sequential=3 burst=6 miss=1 cache=2',lines[-1]),'Incomplete run')
    rows=[]
    for i,line in enumerate(lines[:-1],1):
        hit=re.fullmatch(r'STREAM key=7300a00'+str(i)+r' request=(\d+) upload=(\d+) visible=(\d+) bytes=(\d+) ticks=(\d+)',line)
        must(hit,'Invalid stream result')
        req,up,visible,size,ticks=map(int,hit.groups())
        must(req<=up and up>30 and visible==up+1 and size==(lab/'gfx_hd'/f'7300a00{i}.tex').stat().st_size,
             'Upload time or byte count mismatch')
        rows.append(dict(key=f'7300a00{i}',request=req,upload=up,visible=visible,bytes=size,upload_loop_ticks=ticks))
    archive=out/'archive'
    archive.mkdir(mode=0o700)
    collector=MapFrameArchive(archive,lab/'acbw.bin',0)
    collector.close()
    must(not collector.stats.get('error'),'Could not archive frame ring')
    if mode in ('disabled','collision'):
        must(not collector.stream.saved and not collector.stream.summarize(),
             'Received a stream in a disabled or incompatible slot')
        must(('acbw-stream.bin' in before)==(lab/'acbw-stream.bin').exists(),'Unexpected ring')
        result=dict(mode=mode,proxy_sha256=before['d3d9.dll'],module_sha256=before['gfx_roma01.dll'],
                    frames=collector.stats['frames'],pixels_verified=True,stream_created=False)
        (out/'verified.json').write_text(json.dumps(result,indent=2)+'\n')
        print(json.dumps(result))
        return
    must(len(collector.stream.saved)==1,'Could not capture exactly one stream')
    note=collector.stream.summarize()
    must('stream-report.json' in note,'Cannot analyze the captured stream')
    doc=json.loads((archive/'stream-report.json').read_text())
    stats=doc['snapshots'][0]['report']
    burst_bytes=(lab/'gfx_hd'/'7300b002.tex').stat().st_size
    extra=6 if mode.startswith('bulk') else 0
    bulk_sizes=[(lab/'gfx_hd'/f'7300c00{i}.tex').stat().st_size for i in range(1,extra+1)]
    must(doc['rows']==9+extra and doc['matched_frames']==stats['upload_frames']>=4 and not doc['partial']
         and stats['outcomes']==dict(ok=5+extra,stale=3,missing_or_invalid=1)
         and stats['sources']==dict(base=6+extra,overlay=1,fallback=1,none=1)
         and stats['uploaded_bytes']==sum(r['bytes'] for r in rows)+burst_bytes*2+sum(bulk_sizes),
         'Unexpected upload summary')
    binary=(archive/doc['snapshots'][0]['file']).read_bytes()
    must(binary==(lab/'acbw-stream.bin').read_bytes(),'Archive changed a record')
    hz=struct.unpack_from('<I',binary,12)[0]
    grouped={}
    for seq in range(1,10+extra):
        record=struct.unpack_from('<32I',binary,128*(1+seq))
        grouped.setdefault(record[1],[]).append(record)
    spans=[]
    for frame,group in grouped.items():
        if not any(r[5] in (1,7) for r in group):
            must(not any(any(r[25:31]) for r in group),'Timestamp on skipped group')
            continue
        last=group[-1]
        must(not any(any(r[25:31]) for r in group[:-1]) and
             last[25:27]==(group[0][0],last[0]),'GPU span has wrong boundaries')
        spans.append(dict(frame=frame,first=last[25],last=last[26],ns=last[28],delay=last[29]))
    gpu=stats['gpu']
    expect='valid' if mode=='enabled' or extra else 'disabled'
    must(len(spans)>=4 and gpu['version']==2 and gpu['groups']==len(spans)
         and gpu['counts']=={expect:len(spans)} and gpu['orphan_blocks']==0
         and doc['gpu']['valid_groups']==gpu['valid_groups']
         and struct.unpack_from('<I',binary,24)[0]==len(spans)*2,
         'Unexpected GPU group results '+str(gpu))
    if expect=='valid':
        must(not gpu['partial'] and gpu['valid_groups']==len(spans)
             and gpu['max_ms']==max(s['ns'] for s in spans)/1e6
             and gpu['total_ms']==sum(s['ns'] for s in spans)/1e6,'Incorrect GPU timing')
    else:
        must(gpu['partial'] and gpu['max_ms'] is None and not gpu['issue_cpu_ms']
             and not any(s['delay'] or s['ns'] for s in spans),'GPU data while disabled')
    if mode=='stream-cpu':
        must(not any(binary[128*11:]),'Old rows survived SBT1 migration')
    for seq,(event,source) in enumerate(zip(rows,(2,3,1)),1):
        r=struct.unpack_from('<32I',binary,(seq+1)*128)
        must(r[0]==r[31]==seq and r[1:7]==(event['upload'],event['visible'],int(event['key'],16),
             event['bytes'],1,source) and r[8:11]==(1,1,1),'Event does not match visible resource')
        must(0<r[24]<=event.pop('upload_loop_ticks') and r[14] and r[20] and r[22],
             'Read, copy, update or total time missing')
        event['foreground_ms']=round(r[24]*1000/hz,6)
    must(rows[0]['request']<=30 and stats['phases']['activation_wait']['peak']['seq']==1,
         'Did not enter the loader during activation')
    batch=[]
    for i,status in enumerate((2,1,2,2,3,1),1):
        seq=i+3
        r=struct.unpack_from('<32I',binary,(seq+1)*128)
        must(r[0]==r[31]==seq and r[3]==0x7300b000+i and r[5]==status and
             r[4]==(0 if i==5 else burst_bytes) and r[8]==i and r[9]==7-i,
             'Bad burst order, queue depth, size or disposition')
        must((r[22]>0)==(status==1),'Incorrect UpdateTexture call for stale or rejected row')
        batch.append(dict(key=f'{r[3]:08x}',frame=r[1],ready=r[10],
                          outcome=('','ok','stale','invalid')[status]))
    must(batch[0]['ready']==3 and stats['phases']['backpressure_wait']['peak']['ms']>1,
         'Did not exercise reader backpressure')
    result=dict(proxy_sha256=before['d3d9.dll'],module_sha256=before['gfx_roma01.dll'],
                fixture_sha256=before['stream.exe'],frames=collector.stats['frames'],
                checked_pixels_per_draw=320*240,index_misses=1,cache_hits=2,burst=batch,
                matched_frames=doc['matched_frames'],sources=stats['sources'],sequential=rows,
                mode=mode,gpu=gpu,spans=spans,
                foreground_ms=stats['foreground_ms'],background_read_ms=stats['background_read_ms'])
    if extra:
        bulk=[]
        snapshot=archive/doc['snapshots'][0]['file']
        for frame,group in grouped.items():
            if group[0][0]<10:
                continue
            for record in group:
                i=record[0]-10
                must(record[3:7]==(0x7300c001+i,bulk_sizes[i],1,1) and record[10]==2-i%2,
                     'Bulk pair failed or not ready together')
            sel=stream_times.report(snapshot,archive/'engine-frames.csv',interval=frame+1)['selected']
            must(sel['matched'] and sel['gpu']['status']=='valid','Missing bulk interval')
            bulk.append(dict(frame=frame,rows=len(group),gpu_ms=sel['gpu']['ms'],
                             copy_ms=round(sum(r[20] for r in group)*1000/hz,6),
                             update_ms=round(sum(r[22] for r in group)*1000/hz,6),**sel['engine']))
        split=mode=='bulk'
        must([item['rows'] for item in bulk]==([1]*6 if split else [2]*3),
             'Unexpected bulk boundaries')
        if split:
            must(all(b['frame']==a['frame']+1 for a,b in zip(bulk[::2],bulk[1::2])),
                 'Deferred large texture waited more than one frame')
        result['bulk']=bulk
    (out/'verified.json').write_text(json.dumps(result,indent=2,allow_nan=False)+'\n')
    print(json.dumps(result))

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('bundle',type=Path)
    parser.add_argument('out',type=Path)
    parser.add_argument('--mode',choices=('enabled','disabled','collision','nogpu','stream-cpu',
                                          'bulk','bulk-reference'),
                        default='enabled')
    parser.add_argument('--run',action='store_true')
    args=parser.parse_args()
    if args.run:
        must(os.environ.get('ACB_STREAM_GUARD')=='active','Use tools/pack_guard.py stream')
    folder,inputs=prepare(args.out,args.bundle,args.mode)
    if not args.run:
        print('Built synthetic stream fixture without starting a device.')
        return 0
    wait_idle()
    must(inputs=={str(p.relative_to(folder)):sha(p) for p in folder.rglob('*') if p.is_file()},
         'Fixture changed before launch')
    with (args.out/'run.log').open('xb') as f:
        rc=subprocess.run(['bash','run.sh','stream.exe'],cwd=folder,stdout=f,stderr=subprocess.STDOUT).returncode
    if rc:
        return rc
    check(args.out,args.mode)
    return 0

if __name__=='__main__':
    sys.exit(main())

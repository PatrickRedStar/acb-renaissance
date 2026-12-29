"""Produce a path-free summary of a verified D3D9 series test."""
import argparse
import json
import math
from pathlib import Path
import re
from statistics import median

SHAPES=((2048,2048),(2048,4096),(4096,2048),(4096,4096))
PHASES=('queue_wait','background_read','ready_wait','critical_section_wait','create_system',
        'create_default','lock','copy','unlock','update','release_system','heap_free',
        'other_foreground')
METRICS=('foreground_ms','upload_ms','interval_ms','gpu_ms')

def require(ok):
    if not ok:
        raise ValueError('Incomplete or inconsistent D3D9 series report')

def stats(xs):
    require(all(type(x) in (float,int) and math.isfinite(x) and x>=0 for x in xs))
    return dict(median=round(median(xs),6),peak=max(xs))

def summary(d):
    require(d['mode']=='series' and d['pairs']==12 and d['mips_verified']==306
            and d['checked_pixels_per_draw']==320*240 and len(d['series'])==24)
    gpu=d['gpu']
    require(gpu['version']==3 and gpu['valid_groups']==gpu['groups']>=24 and not gpu['partial'])
    result={k:d[k] for k in ('proxy_sha256','module_sha256','fixture_sha256')}
    require(all(re.fullmatch('[a-f0-9]{64}',s) for s in result.values()))
    vm=d['address_space']
    samples=vm['samples']
    require(len(samples)==36 and 0<vm['addressable']<=2**32)
    result.update(frames=int(d['frames']),gpu_groups=int(gpu['valid_groups']),sbt=3,
                  pairs=12,readback_levels=306,pixels_per_level=320*240,
                  bytes_in_queue_tests=0,addressable_bytes=int(vm['addressable']),layouts=[])
    last_frame=0
    for g,(w,h) in enumerate(SHAPES):
        levels=max(w,h).bit_length()
        size=20+sum(16*((max(w>>m,1)+3)//4)*((max(h>>m,1)+3)//4) for m in range(levels))
        rows=d['series'][6*g:6*g+6]
        for j,r in enumerate(rows):
            i=g*6+j
            require((r['key'],r['width'],r['height'],r['mips'],r['uploaded_bytes'],r['pair'])==
                    (f'{0x7300d001+i:08x}',w,h,levels,size,i//2+1))
            require(r['affected_frame']==r['frame']+1<=result['frames'])
            require(r['frame']==last_frame+1 if j%2 else r['frame']>=last_frame+2)
            last_frame=r['frame']
            p=r['phases_ms']
            require(abs(sum(p[k] for k in PHASES[3:])-r['foreground_ms'])<.00001
                    and r['foreground_ms']<=r['upload_ms'])
        mem=samples[9*g:9*g+9]
        for i,s in enumerate(mem):
            require((s['group'],s['pair'],s['phase'])==
                    (g,i//3,('before','queued','drained')[i%3]))
            require(s['free']+s['committed']+s['reserved']==vm['addressable']
                    and 0<=s['largest_free']<=s['free'] and min(s['reserved'],s['committed'])>=0)
        def delta(step):
            return [mem[i+step]['committed']-mem[i]['committed'] for i in range(0,9,3)]
        peak=max(rows,key=lambda x:x['upload_ms'])
        result['bytes_in_queue_tests']+=size*len(rows)
        result['layouts'].append(dict(width=w,height=h,levels=levels,bytes_each=size,
            requests=len(rows),times={k:stats([r[k] for r in rows]) for k in METRICS},
            phases_ms={k:stats([r['phases_ms'][k] for r in rows]) for k in PHASES},
            peak_upload_frame=int(peak['frame']),
            peak_upload_phases_ms={k:peak['phases_ms'][k] for k in PHASES[3:]},
            committed_change_bytes=dict(queued=delta(1),drained=delta(2)),
            min_largest_free_bytes=min(s['largest_free'] for s in mem)))
    return result

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('verified',type=Path)
    print(json.dumps(summary(json.loads(parser.parse_args().verified.read_text())),indent=2,allow_nan=False))

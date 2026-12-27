#!/usr/bin/env python3
"""Offline summary of 13 complete mesh traces from a verified D3D9 lab."""
import argparse
import json
import math
from pathlib import Path
import statistics
import sys
HERE=Path(__file__).resolve().parent
sys.path[:0]=[str(HERE),str(HERE.parent/'tools')]
import lab_suite as lab
import mesh_times as mesh

def stats(values):
    ordered=sorted(values)
    return dict(n=len(values),median_ms=round(statistics.median(ordered),6),
                p95_ms=round(ordered[math.ceil(0.95*len(values))-1],6),max_ms=round(ordered[-1],6),
                sum_ms=round(sum(ordered),6))

def summarize(folder,dist):
    candidate=lab.check(folder,dist)
    suite=json.loads((folder/'suite.json').read_text())
    lab.require(suite['candidate']==candidate and list(suite['fixtures'])==list(lab.FIXTURES),'Incomplete suite')
    samples=[]
    fixtures={}
    for name in lab.FIXTURES[:-3]:
        path=folder/(name+'-mesh.bin')
        lab.require(not path.is_symlink() and path.is_file(),'Absent trace or link')
        report=mesh.report(path)
        lab.require(report['standalone'] and report['rows'] and not any(report[k] for k in
            ('errors','torn','invalid','overwritten')),'Malformed fixture trace')
        (_,freq,n),data=mesh._snapshot(path)
        rows=[mesh.BLOCK.unpack_from(data,(i+1)*64) for i in range(1,n+1)]
        key=report['slowest_chunks'][0]['key']
        lab.require(all(f'{r[3]:08x}'==key for r in rows) and
                    sum(r[5] for r in rows)==rows[-1][6],'Incomplete build')
        times=[tuple(t*1000/freq for t in r[8:13]) for r in rows]
        samples.extend(times)
        peak=report['slowest_chunks'][0]
        fixtures[name]=dict(key=key,chunks=n,vertices=sum(r[7] for r in rows),total_ms=report['total_ms'],
                            max_ms=peak['total_ms'],peak_stage=max(peak['phases_ms'],key=peak['phases_ms'].get))
    return dict(candidate=candidate,chunks=stats([sum(t) for t in samples]),
                phases={k:stats([t[i] for t in samples]) for i,k in enumerate(mesh.PHASES)},fixtures=fixtures)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('lab',type=Path)
    p.add_argument('--dist',type=Path,default=HERE.parent/'dist')
    args=p.parse_args()
    print(json.dumps(summarize(args.lab.resolve(),args.dist.resolve()),indent=2,allow_nan=False))

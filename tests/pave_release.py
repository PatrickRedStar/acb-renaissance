"""Verify the observer against known D3D9 state and export only numeric results."""
import argparse
import hashlib
import json
from pathlib import Path
import sys

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import activation

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def verify(folder):
    if sha(folder/'eccbb5a1.vs')!='78807fb8c184f0588cdfe97a17381ce38dd28182f15ce05ee2b1053f85f35e49':
        raise ValueError('Different ground vertex program')
    files={'observer':ROOT/'next/paving/rp_observe.h','fixture':ROOT/'tests/pave_observe_gpu.c'}
    for path in files.values():
        if sha(path)!=sha(folder/path.name):
            raise ValueError('Different test or observer')
    lines=(folder/'pave-observe.txt').read_text(encoding='ascii').splitlines(keepends=True)
    if len(lines)!=25 or lines[-1].strip()!='PASS':
        raise ValueError('Incomplete D3D9 run')
    results=[]
    for i,flags in enumerate([0,0,0,2,1,4,0x30,0x40,0x40,16,0x180,0],1):
        p=activation.report(lines[2*i-2:2*i])
        sample=p['paving_mesh']['last'][0]
        if (p['bad_rows'] or sample['frame']!=i or sample['flags']!=flags or
            sample['family']!=(i if i<4 else 1) or
            sample['span']!={2:5,7:4,8:3}.get(i,7) or
            sample['full']!={2:5,3:0,7:4,8:3}.get(i,7) or
            sample['uv']!=[64 if i==11 else 1.25,-.5] or
            sample['mix']!=[2,.75,3.125,8 if i==11 else -.125]):
            raise ValueError('Wrong ground sample '+str(i))
        results.append({k:sample[k] for k in ('frame','family','flags','issues','span','full')})
    summary=activation.report(lines)['paving_mesh']
    if (summary['records'],summary['matched'],len(summary['last']))!=(12,4,9):
        raise ValueError('Mismatched reader window')
    return dict(schema=1,scene='D3D9 state only, synthetic buffers',vs='eccbb5a1',
                checks=results,**{k:sha(f) for k,f in files.items()})

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('lab',type=Path)
    print(json.dumps(verify(cli.parse_args().lab),indent=2))

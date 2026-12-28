"""Reproducible, bounded D3D9 runs across one local paired-material bundle."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import pack_lab

SUNS={'main':(.90,-.30,.32),'high':(.28,.64,.71),'reverse':(-.90,.30,.32)}

def check(ok,why):
    if not ok:
        raise ValueError(why)

def sha(path):
    check(not path.is_symlink() and path.is_file(),'Expected regular lab file')
    with path.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()

def read(path):
    return json.loads(path.read_text(encoding='utf-8'))

def batches(bundle):
    data=read(bundle/'materials.json')
    keys=set()
    observed=[]
    other=[]
    for r in data['pairs']:
        for k in (r['diffuse'],r['normal']):
            check(k not in keys and re.fullmatch('[a-f0-9]{8}',k),'Invalid materials or duplicate')
            keys.add(k)
        (observed if r['frames'] else other).append(r)
    check(keys and len(keys)==data['summary']['files']==2*data['summary']['pairs'],'Incomplete metadata')
    check(len(observed)==data['summary']['observed'],'Incomplete observation data')
    check({k+'.tex' for k in keys}==set(read(bundle/'pack.json')['files']),'File inventory mismatch')
    # Separate the locally observed materials for a compact viewer.
    for rows in (observed,other):
        for i in range(0,len(rows),15):
            yield rows[i:i+15]

def verify_inputs(folder,rows,manifest):
    doc=read(folder/'inputs.json')
    check(doc['private'] and doc['side']==512 and sha(folder/'pack.exe')==doc['exe_sha256'],'Different binary')
    for f in ('run.sh','launch.sh'):
        check(sha(folder/f)==sha(HERE/f),'Different launcher')
    for c,row in zip(doc['cases'],rows,strict=True):
        for role in ('diffuse','normal'):
            key=row[role]
            name=key+'.tex'
            check(c[role]['key']==key,'Unexpected pair')
            for d,tag,field in [('gfx_hd','original_sha256','source'),('gfx_r01','overlay_sha256','result')]:
                check(sha(folder/d/name)==c[role][tag]==manifest[name][field],'Different map '+key)
    return doc

def measurements(folder,rows,doc):
    s=(folder/'run.log').read_text(errors='replace')
    groups=re.findall(r'^probes=(\d+) fixed_BGRA=(\d+),(\d+),(\d+),(\d+)$',s,re.M)
    check(len(groups)==1 and s.splitlines().count('PASS pack')==1 and 'FAIL' not in s,'Incomplete GPU run')
    total,*fixed=map(int,groups[0])
    check(total==3072*len(rows) and max(fixed)<=total,'Unexpected probe count')
    lines=(folder/'pack-results.jsonl').read_text().splitlines()
    out=[]
    for raw,r,c in zip(lines,rows,doc['cases'],strict=True):
        m=json.loads(raw)
        check(all(m[f]==r[f] for f in ('diffuse','normal')),'Wrong key')
        check(m['pixels']==512**2 and m['tail_mip']==c['tail'],'Unexpected crop or tail')
        check(all(0<m[k]<=m['pixels'] for k in ('color_changed','xy_changed','lit_changed')),'No effect')
        check(0<m['lit_rgb_mae']<=m['peak']<=255,'Invalid colour difference')
        check(m['alpha_changed']==m['far_changed']==m['repeat_changed']==0,'Unstable map')
        path=folder/('pair-'+r['diffuse']+'.ppm')
        check(path.stat().st_size==16+1024*512*3 and not path.is_symlink(),'Invalid readback')
        with path.open('rb') as f:
            check(f.read(16)==b'P6\n1024 512\n255\n','Bad PPM')
        out.append(dict(m,kind=r['kind'],observed=bool(r['frames'])))
    return dict(probes=total,fixed_BGRA=fixed,rows=out)

def wait_idle():
    for _ in range(60):
        proc=subprocess.run(['nvidia-smi','--query-gpu=utilization.gpu','--format=csv,noheader,nounits'],
                            check=True,capture_output=True,text=True,timeout=10)
        values=list(map(int,proc.stdout.split()))
        if values and min(values)>=0 and max(values)<25:
            return
        time.sleep(2)
    sys.exit(75)

def main():
    arg=argparse.ArgumentParser(description=__doc__)
    arg.add_argument('bundle',type=Path)
    arg.add_argument('gfx_hd',type=Path)
    arg.add_argument('inventory',type=Path)
    arg.add_argument('output',type=Path)
    arg.add_argument('--run',action='store_true',help='Only via tools/pack_guard.py matrix')
    arg.add_argument('--lighting',choices=SUNS,default='main')
    arg.add_argument('--first',type=int,default=1)
    arg.add_argument('--last',type=int,default=9999)
    a=arg.parse_args()
    check(not a.run or os.getenv('ACB_MATRIX_GUARD')=='active','Use tools/pack_guard.py matrix')
    pack=a.bundle.resolve()
    manifest=read(pack/'pack.json')['files']
    jobs=list(batches(pack))
    check(1<=a.first<=len(jobs) and a.last>=a.first,'Unexpected range')
    root=a.output.resolve()
    check(not any((p/'.git').exists() for p in (root,*root.parents)) and
          not any(root.is_relative_to(p) for p in (pack,a.gfx_hd.resolve(),HERE.parent)), 'Use a separate private folder')
    for idx,rows in enumerate(jobs,1):
        if not a.first<=idx<=a.last: continue
        folder=root/('batch-%02d'%idx)
        pairs=[r['diffuse']+':'+r['normal'] for r in rows]
        print('Preparing',idx,'of',len(jobs),len(rows),'pairs',flush=True)
        pack_lab.prepare(a.gfx_hd,pack/'gfx_r01',folder,pairs,a.inventory,direction=SUNS[a.lighting])
        check((folder/'fixture.h').read_text().startswith('#define SIDE 512\n'+pack_lab.lighting(SUNS[a.lighting])[0]),
              'Different light direction')
        doc=verify_inputs(folder,rows,manifest)
        if not a.run: continue
        wait_idle()
        with (folder/'run.log').open('xb') as f:
            rc=subprocess.run(['bash','run.sh','pack.exe'],cwd=folder,stdout=f,stderr=subprocess.STDOUT).returncode
        if rc:sys.exit(rc)
        check(doc==verify_inputs(folder,rows,manifest),'Inputs changed')
        report=measurements(folder,rows,doc)
        with (folder/'verified.json').open('x') as f:
            json.dump(report,f,indent=2)
        print('Verified',idx,report['probes'],'probes',flush=True)

if __name__=='__main__':
    if sys.argv[1:2] == ['light']:
        from mix_light import main as light_main
        light_main(sys.argv[2:])
    elif sys.argv[1:2] == ['atlas-mix']:
        from atlas_mix import main as atlas_mix_main
        atlas_mix_main(sys.argv[2:])
    elif sys.argv[1:2] == ['chart']:
        from cliff_sweep import main as chart_main
        chart_main(sys.argv[2:])
    elif sys.argv[1:2] == ['cliff']:
        from cliff_lab import main as cliff_main
        cliff_main(sys.argv[2:])
    elif sys.argv[1:2] == ['zinc-replay']:
        from zinc_replay import main as replay_main
        replay_main(sys.argv[2:])
    elif sys.argv[1:2] == ['zinc']:
        from zinc_lab import main as zinc_main
        zinc_main(sys.argv[2:])
    elif sys.argv[1:2] == ['metal']:
        from metal_lab import main as metal_main
        metal_main(sys.argv[2:])
    elif sys.argv[1:2] == ['mix']:
        from mix_matrix import main as mix_main
        mix_main(sys.argv[2:])
    else:
        main()

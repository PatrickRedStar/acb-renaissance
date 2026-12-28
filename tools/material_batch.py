"""Reconstruct selected HD material pairs into a new local staging pack."""
import argparse
from collections import Counter
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import subprocess
import tempfile
import time

ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'tools/reliefpack'
KINDS={'tile','masonry','wood','plaster','ground','metal','stone','marble','ceramic','profile','contour'}
TOKEN=re.compile('[a-f0-9]{8}')
# The guarded batch is started with python -I. Resolve the same local allowlist
# without relying on an import search path or accepting arbitrary queue labels.
QUEUE=runpy.run_path(str(ROOT/'tools/material_queue.py'))
MIP_TOKEN=runpy.run_path(str(ROOT/'tools/select_mips.py'))['token']
TRIM_PAIR='2e1d0e1bb342e5553b21b4133e68be3b0aa89436ae3b21ef915610a51bd73218'
TRIM_SOURCE=ROOT/'tools/trim_lod.cpp'
# One treatment per signed input pair. Unseen sources retain their original policy.
TONE_FILTERS=json.loads((SRC/'tone_selection.json').read_text())
if not all(re.fullmatch('[a-f0-9]{64}',sig) and
           re.fullmatch(r'(?:firm-)?tone-(?:near|mips|all)|(?:parent|blend|slope|curve)-tone-near|pyramid-tone-all',mode)
           for sig,mode in TONE_FILTERS.items()):
    raise ValueError('Invalid tone policy')
# Signatures of the two contour pairs with a repeated mid-distance
# regression. Include both roles, kind and both source digests.
PANEL_MIPS=frozenset({
    '4e6a332f5c25b3e5ab5e5b21461c6892f7fb5a88d330019e400fe64b44356bd9',
    '3023281b749f42c99e096a42d97ef19754f0bc1f55d1758d1064d9ddcfcbaf91',
})


def sha(path):
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()


ATLAS=runpy.run_path(str(ROOT/'tools/atlas_rules.py'))
ATLAS_KEYS=set(ATLAS['PAIRS']) | {n for n,_ in ATLAS['PAIRS'].values()}


def select(doc,*,atlas=False):
    tasks=[]
    used=set()
    for item in doc['items']:
        if item['kind']=='review':continue
        d,n=item['diffuse'],item['normal']
        if (item['kind'] not in KINDS or d==n or not TOKEN.fullmatch(d) or not TOKEN.fullmatch(n)
                or d in used or n in used):
            raise ValueError('Unclassified, reused or invalid keys')
        if not atlas and {d,n}&ATLAS_KEYS:
            raise ValueError('Reserved atlas pair requires --atlas')
        if item['kind']=='contour' or d in QUEUE['CONTOURS']:
            if item['kind']!='contour' or not QUEUE['contour_candidate'](
                    d,n,item.get('stem'),item.get('signal'),item.get('invalid')):
                raise ValueError('Unverified contour pair '+d)
        used.update((d,n))
        tasks.append({k:item[k] for k in ('diffuse','normal','kind','frames','calls')})
    return tasks


def expected(table):
    data={}
    for line in table.read_text().splitlines():
        token,size,name=line.split('\t')
        if not re.fullmatch('[a-f0-9]{64}',token) or name in data:raise ValueError('Invalid source manifest')
        data[name]=(int(size),token)
    return data


def prepare(job,src,hashes,folder,policy='base',selection=None):
    files=[job[k]+'.tex' for k in ('diffuse','normal')]
    contour=job['kind']=='contour'
    inputs=files+(['w_'+files[0]] if contour else [])
    for name in inputs:
        p=src/name
        if name not in hashes or p.is_symlink() or not p.is_file() or (p.stat().st_size,sha(p))!=hashes[name]:
            raise ValueError('Source mismatch '+name)
    with tempfile.TemporaryDirectory(dir=folder/'scratch') as temp:
        signature=MIP_TOKEN(job['diffuse'],job['normal'],job['kind'],*(hashes[n][1] for n in files))
        strong=not contour and (policy=='strong' or (policy=='tuned' and selection.get(job['diffuse'])==signature))
        panel=contour and policy=='tuned' and signature in PANEL_MIPS
        extra=['--panel-mips'] if panel else ['--strong-mips'] if strong else []
        tone=TONE_FILTERS.get(signature) if not contour and policy=='tuned' else None
        if tone:
            extra.append('--'+tone)
        run=subprocess.run([folder/'worker',src,temp,job['diffuse'],job['normal'],job['kind'],*extra],
                           text=True,capture_output=True,timeout=140)
        if run.returncode:
            reason=run.stderr.strip()
            if contour and run.returncode==2 and reason=='No aligned edge support':
                return dict(job,status='deferred',reason=reason)
            if run.returncode==2 and reason in {'No shared mip','No close-range level',
                    'UV aspect mismatch or narrow strip','Too few recoverable blocks',
                    'Too many invalid directions','Cutout diffuse requires separate processing',
                    'Uncertain normal channel layout'}:
                return dict(job,status='deferred',reason=reason)
            raise RuntimeError('Worker failed on '+files[0]+': '+reason[:200])
        metrics=json.loads(run.stdout)
        if strong and policy=='tuned' and signature==TRIM_PAIR:
            target=Path(temp)/'moulding'
            target.mkdir()
            counts=json.loads(subprocess.check_output([folder/'trim_lod',src,temp,target],timeout=45))
            if [r['mip'] for r in counts]!=[1,2,3] or not all(r['accepted']>0 for r in counts):
                raise ValueError('Missing trim reconstruction')
            metrics['trim_lod']=counts
            os.replace(target/files[1],Path(temp)/files[1])
        output={}
        for name in files:
            p=Path(temp)/name
            if (not p.is_file() or p.is_symlink() or p.stat().st_size!=hashes[name][0]
                    or p.read_bytes()[:20]!=(src/name).read_bytes()[:20]):
                raise ValueError('Changed layout '+name)
            digest=sha(p)
            if digest==hashes[name][1]:raise ValueError('No material change')
            output[name]=dict(source=hashes[name][1],result=digest,bytes=p.stat().st_size)
        for name in files:
            os.link(Path(temp)/name,folder/'gfx_r01'/name)
        if tone:
            metrics['tone_filter']=tone
        if panel:
            metrics['panel_mips']=True
        return dict(job,status='encoded',files=output,strong_mips=strong,**metrics)


def run(a):
    src=a.gfx_hd.resolve(strict=True)
    target=a.out.resolve()
    if (target.is_relative_to(ROOT) or target.is_relative_to(src) or
            target.is_relative_to(src.parent) or a.out.is_symlink() or a.out.exists()):
        raise ValueError('Choose a new work folder outside the game, source snapshot and repository')
    if not 1<=a.jobs<=4 or (a.limit is not None and a.limit<=0):
        raise ValueError('Check --limit and --jobs')
    request=json.loads(a.queue.read_text())
    worker=SRC/'worker.cpp'
    atlas=getattr(a,'atlas',False)
    if atlas:
        if a.limit is not None or a.mip_policy!='base':
            raise ValueError('Atlas experiments require the full group and --mip-policy base')
        request=ATLAS['atlas_queue'](request,sha(a.manifest),sha(a.queue))
        worker=ROOT/'tools/atlas_surface.cpp'
    jobs=select(request,atlas=atlas)[:a.limit]
    if not jobs:raise ValueError('Empty material selection')
    hashes=expected(a.manifest)
    target.mkdir(mode=0o700,parents=True,exist_ok=False)
    (target/'scratch').mkdir()
    (target/'gfx_r01').mkdir()
    flags=['-std=c++17','-O3','-Wall','-Wextra','-Werror','-ffp-contract=off']
    recipe={name:sha(SRC/name) for name in ['worker.cpp','bc.hpp','signal.hpp','contour.hpp','mip_selection.json','tone_selection.json']}
    selection=json.loads((SRC/'mip_selection.json').read_text())
    extra_sources={p.name:sha(p) for p in (worker,ROOT/'tools/atlas_rules.py')} if atlas else {}
    subprocess.run(['g++',*flags,worker,'-o',target/'worker'],check=True)
    if not atlas and a.mip_policy=='tuned' and any(job['diffuse']=='9f798707' for job in jobs):
        extra_sources[TRIM_SOURCE.name]=sha(TRIM_SOURCE)
        subprocess.run(['g++',*flags,TRIM_SOURCE,'-o',target/'trim_lod'],check=True)
    print('Selected',len(jobs),'pairs. Building privately.',flush=True)
    start=time.monotonic()
    report={'schema':1,'queue':sha(a.queue),'inputs':sha(a.manifest),'recipe':recipe,
            'selected':len(jobs),'items':[],'flags':flags,'mip_policy':a.mip_policy}
    if atlas:
        report.update(atlas_sources=extra_sources,mip_policy='atlas')
    elif TRIM_SOURCE.name in extra_sources:
        report['trim_solver']=extra_sources[TRIM_SOURCE.name]
    if request.get('lab_only') or request.get('approved_for_game') is False:
        report['lab_only']=True
    with (target/'progress.jsonl').open('x') as log:
        with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool:
            jobs_by_result=[pool.submit(prepare,job,src,hashes,target,a.mip_policy,selection) for job in jobs]
            try:
                for future in concurrent.futures.as_completed(jobs_by_result):
                    item=future.result()
                    if atlas and item['status']=='encoded':
                        item.update(strong_mips=True,tone_filter='pyramid-tone-all')
                    report['items'].append(item)
                    print(json.dumps(item,sort_keys=True),file=log,flush=True)
                    n=len(report['items'])
                    if n%10==0 or n==len(jobs):
                        print(f'{n}/{len(jobs)} pairs, {time.monotonic()-start:.1f} s',flush=True)
            except BaseException:
                for f in jobs_by_result:f.cancel()
                raise
    for name,digest in recipe.items():
        if sha(SRC/name)!=digest:raise ValueError('Source changed during build')
    for name,digest in extra_sources.items():
        if sha(ROOT/'tools'/name)!=digest:raise ValueError('Atlas source changed during build')
    report['items'].sort(key=lambda i:i['diffuse'])
    report['totals']=Counter(i['status'] for i in report['items'])
    report['accepted_kinds']=Counter(i['kind'] for i in report['items'] if i['status']=='encoded')
    report['bytes']=sum(info['bytes'] for i in report['items'] for info in i.get('files',{}).values())
    with (target/'batch.json').open('x') as f:json.dump(report,f,indent=2,sort_keys=True)
    print(report['totals'])


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('gfx_hd',type=Path)
    cli.add_argument('manifest',type=Path)
    cli.add_argument('queue',type=Path)
    cli.add_argument('out',type=Path)
    cli.add_argument('--jobs',type=int,default=2)
    cli.add_argument('--limit',type=int)
    cli.add_argument('--mip-policy',choices=('tuned','base','strong'),default='tuned')
    cli.add_argument('--atlas',action='store_true',help='Lab-only guarded atlas study on a full draw queue')
    run(cli.parse_args())

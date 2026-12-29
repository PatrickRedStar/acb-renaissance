"""Assemble an offline bundle only from fully verified colour/normal pairs."""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import tempfile

ROOT=Path(__file__).resolve().parents[1]


def require(value, message):
    if not value:
        raise ValueError(message)


def sha(path):
    require(not path.is_symlink() and path.is_file(),'Expected a regular file')
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()


def read(path):
    require(not path.is_symlink() and path.is_file(),'Invalid metadata path')
    return json.loads(path.read_text(encoding='utf-8'))


def shortlist(batch, qc):
    require(qc.get('complete') is True and qc.get('schema')==batch.get('schema')==1,'Incomplete checks')
    reviewed={row['file']:row for row in qc['files']}
    require(len(reviewed)==len(qc['files'])==qc['summary']['expected']==qc['summary']['checked'],
            'Missing entries or duplicate reports')
    accepted={}
    pairs=[]
    all_files=set()
    require(len(batch['items'])==batch['selected'],'Incomplete batch')
    for item in batch['items']:
        if item['status']=='deferred':continue
        require(item['status']=='encoded','Unknown entry')
        names={item['diffuse']+'.tex':'diffuse',item['normal']+'.tex':'normal'}
        require(len(names)==2 and not all_files.intersection(names) and set(item['files'])==set(names),
                'Not an independent pair')
        all_files.update(names)
        for name,role in names.items():
            require(re.fullmatch(r'[0-9a-f]{8}\.tex',name) and name in reviewed,'Wrong name')
            r=reviewed[name]
            require(r['status']=='pass' and not r['errors'] and not r['review'] and r['role']==role and
                    r['changed_pixels']>0 and r['source_sha256']!=r['new_sha256'],'Unresolved quality check '+name)
            require(r['bytes']==item['files'][name]['bytes'] and
                    r['new_sha256']==item['files'][name]['result'] and
                    r['source_sha256']==item['files'][name]['source'],'Mismatched batch and check')
            for level in r['levels']:
                require(not level['bytes_changed'] or
                        (max(r['width'],r['height'])>>level['mip'])>128,'Changed distant mip')
            accepted[name]=item['files'][name]
        pairs.append({key:item[key] for key in ('diffuse','normal','kind','frames','calls')})
    require(accepted and set(reviewed)==all_files,'Unaccounted files')
    return accepted,pairs


def validate_relit(doc):
    changed=[i for i in doc['items'] if 'relit' in i]
    if not changed and 'relit_solver' not in doc:
        return
    probe=read(ROOT/'docs/relit-01.json')
    require(doc['relit_solver']==probe['sources']['tools/relit_lod.cpp']==sha(ROOT/'tools/relit_lod.cpp')
            and doc['relit_qc']==probe['results']['qc.json'],'Stale compressed light study')
    require(len(changed)==2 and {(i['diffuse'],i['normal']) for i in changed}==
            {('0ee03349','37b3f468'),('09b78fe1','53d5ce92')},'Unexpected light study pairs')
    for item in changed:
        require(item['status']=='encoded' and set(item['relit'])==set(item['files']),'Partial light study')
        for k,r in item['relit'].items():
            require(r['before']==probe['maps'][k] and r['blocks']==probe['blocks'][k] and
                    item['files'][k]['result']==probe['candidate'][k] and
                    item['files'][k]['source']==probe['origin'][k],'Different light study inputs')


def build(batch,checks,proxy,out):
    inputs=[p.resolve() for p in (batch,checks,proxy,ROOT)]
    require(not os.path.lexists(out) and not any(out.resolve().is_relative_to(p) for p in inputs),
            'Choose a new local destination outside Git and inputs')
    doc=read(batch/'batch.json')
    require(not doc.get('lab_only'),'Lab profiles have no verified game bindings')
    validate_relit(doc)
    for row in doc['items']:
        if 'trim_lod' in row:
            require(row['diffuse']=='9f798707' and row['normal']=='d8486d16' and
                    doc.get('trim_solver')==sha(ROOT/'tools/trim_lod.cpp'),'Stale trim normal profile')
    for name in ['worker.cpp','bc.hpp','signal.hpp','contour.hpp','mip_selection.json','tone_selection.json']:
        require(sha(ROOT/'tools/reliefpack'/name)==doc['recipe'][name],'Stale worker')
    files,pairs=shortlist(doc,read(checks))
    require({p.name for p in (batch/'gfx_r01').iterdir()}==set(files),'Unexpected asset')
    out.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as stage:
        tree=Path(stage)/'bundle'
        dist=tree/'dist'
        dist.mkdir(parents=True)
        for src,names in ((proxy/'dist',('overlay.json','d3d9.dll')),
                          (ROOT/'dist',('manifest.json','candidate.json','gfx_roma01.dll'))):
            for name in names:
                digest=sha(src/name)
                shutil.copyfile(src/name,dist/name)
                require(sha(dist/name)==digest,'Binary staging mismatch')
        module=sha(dist/'gfx_roma01.dll')
        overlay=sha(dist/'d3d9.dll')
        expected=read(dist/'manifest.json')
        info=read(dist/'overlay.json')
        require(module==expected['module_sha256']==read(dist/'candidate.json')['sha256'] and
                overlay==info['proxy_sha256'] and info['base_proxy_sha256']==expected['proxy_sha256'],
                'Module or proxy mismatch')
        maps=tree/'gfx_r01'
        maps.mkdir()
        for i,(name,ref) in enumerate(files.items(),1):
            src=batch/'gfx_r01'/name
            require(src.is_file() and not src.is_symlink(),'Unexpected source')
            shutil.copyfile(src,maps/name)
            require(sha(maps/name)==ref['result'] and (maps/name).stat().st_size==ref['bytes'],
                    'Unexpected content '+name)
            if i%100==0:print('Staged',i,'of',len(files),flush=True)
        metadata=dict(schema=1,module_sha256=module,proxy_sha256=overlay,files=files)
        (tree/'pack.json').write_text(json.dumps(metadata,sort_keys=True,indent=2)+'\n')
        summary=dict(pairs=len(pairs),categories=Counter(row['kind'] for row in pairs),files=len(files),
                     size=sum(f['bytes'] for f in files.values()),
                     observed=sum(bool(row['frames']) for row in pairs),adjacent_calls=sum(row['calls'] for row in pairs))
        (tree/'materials.json').write_text(json.dumps(dict(summary=summary,pairs=pairs),indent=2)+'\n')
        require(not os.path.lexists(out),'Destination appeared during assembly')
        tree.rename(out)
    print(json.dumps(summary,sort_keys=True))


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    for name in ['batch','checks','proxy','out']:cli.add_argument(name,type=Path)
    a=cli.parse_args()
    build(a.batch,a.checks,a.proxy,a.out)

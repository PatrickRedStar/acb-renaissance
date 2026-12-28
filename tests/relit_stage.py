"""Rebuild two pairs in a separate package. Reuse only byte-verified evidence."""
import argparse
import json
import os
from pathlib import Path
import shutil
import sys
import tempfile

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import relit
from relit import require,sha,read,private,lab_suite,MAPS,ROOT
from material_bundle import shortlist
import pack_matrix as matrix
import motion_summary as motion


def store(p,v):
    with p.open('x') as out:
        json.dump(v,out,indent=2,sort_keys=True,allow_nan=False)
        out.write('\n')


def assemble(previous,prior_qc,bundle,base,control,lab,out,output_qc):
    private(out)
    private(output_qc.parent)
    require(not os.path.lexists(out) and not os.path.lexists(output_qc) and
            not any(out.is_relative_to(p) or output_qc.is_relative_to(p)
                    for p in (previous,bundle,base,control,lab))
            and not output_qc.is_relative_to(out),'use fresh isolated destinations')
    rows,proof=relit.check(argparse.Namespace(bundle=bundle,base=base,control=control,lab=lab))
    require(len(rows)==24 and all(r['cases'][1]['aba16']<r['cases'][0]['aba16'] for r in rows),
            'motion criteria not met')
    old=read(previous/'batch.json')
    report=read(prior_qc)
    incoming=read(lab/'qc.json')
    files,pairs=shortlist(old,report)
    require(files==read(bundle/'pack.json')['files'] and pairs==read(bundle/'materials.json')['pairs']
            and not old.get('lab_only') and len(files)==720,'different control package')
    require(all(report[k]==incoming[k] for k in ('units','review_thresholds','schema','complete'))
            and incoming['summary']['statuses']=={'pass':4},'different quality rules')
    fresh={r['file']:r for r in incoming['files']}
    require(set(fresh)==set(MAPS),'wrong changes')
    # Bind every prior QC row to the original HD file and exactly the same compressed bytes.
    for name,item in files.items():
        p=base/name
        require(not p.is_symlink() and sha(p)==item['source'],'wrong HD source')
    report['files']=[fresh.get(f['file'],f) for f in report['files']]
    report['summary']['changed_pixels']=sum(f['changed_pixels'] for f in report['files'])
    for row in old['items']:
        if row.get('normal','')+'.tex' not in MAPS:
            continue
        require(row['status']=='encoded' and set(row['files'])<=set(MAPS),'different pair')
        row['relit']={}
        for name,item in row['files'].items():
            require(item['result']==proof['maps'][name] and proof['candidate'][name]!=item['result'],
                    'different starting map')
            row['relit'][name]=dict(before=item['result'],blocks=proof['blocks'][name])
            item['result']=proof['candidate'][name]
    old['relit_solver']=sha(relit.SOLVER)
    old['relit_qc']=sha(lab/'qc.json')
    final,after=shortlist(old,report)
    require(after==pairs,'material identities changed')
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        stage=Path(tmp)/'material'
        maps=stage/'gfx_r01'
        maps.mkdir(mode=0o700,parents=True)
        for k,r in final.items():
            src=(lab if k in MAPS else previous)/'gfx_r01'/k
            dest=maps/k
            require(src.is_file() and not src.is_symlink(),'bad material path')
            shutil.copyfile(src,dest)
            require(dest.stat().st_size==r['bytes'] and sha(dest)==r['result'],'wrong compressed map')
        store(stage/'batch.json',old)
        store(output_qc,report)
        stage.rename(out)
    print('Changed 4 verified maps. Retained 716 checks of byte-identical inputs and outputs.')


def reuse(bundle,prior,out):
    private(out)
    require(not os.path.lexists(out) and not out.is_relative_to(prior) and
            not out.is_relative_to(bundle),'new destination required')
    spec=read(bundle/'pack.json')['files']
    out.mkdir(mode=0o700)
    changed=[]
    for i,group in enumerate(matrix.batches(bundle),1):
        if any(r['normal']+'.tex' in MAPS for r in group):
            changed.append(i)
            continue
        name=f'batch-{i:02d}'
        old=prior/name
        dest=out/name
        require(not old.is_symlink() and old.is_dir(),'missing lab')
        dest.mkdir()
        # Copy checked data only, omitting temporary prefixes and caches.
        for key in ('gfx_hd','gfx_r01'):
            (dest/key).mkdir()
            for row in group:
                for role in ('diffuse','normal'):
                    filename=row[role]+'.tex'
                    src=old/key/filename
                    require(src.is_file() and not src.is_symlink(),'missing map')
                    shutil.copyfile(src,dest/key/filename)
        names=['inputs.json','pack.exe','run.sh','launch.sh','run.log','pack-results.jsonl',
               'verified.json','motion.jsonl','cross.jsonl']
        names.extend('pair-'+r['diffuse']+'.ppm' for r in group)
        for k in names:
            require((old/k).is_file() and not (old/k).is_symlink(),'missing lab artefact')
            shutil.copyfile(old/k,dest/k)
        verified=matrix.verify_inputs(dest,group,spec)
        require(matrix.measurements(dest,group,verified)==read(dest/'verified.json'),'different result')
        for cross in (False,True):
            require(len(list(motion.batch_report(dest,group,spec,cross)))==len(group)*len(motion.PATHS),'missing motion')
    print('Rebuild these matrix groups:',changed)


def compare(old,new,old_ember,new_ember,old_matrix,new_matrix,report,out):
    private(out.parent)
    require(not os.path.lexists(out),'new evidence path required')
    bench=read(report)
    controls=[read(p) for p in (old_ember,new_ember)]
    a,b=controls
    require(sha(old_ember)==bench['control'] and a['maps']==bench['maps'] and
            b['maps']==dict(a['maps'],**bench['candidate']) and
            all(a[k]==b[k] for k in ('module','preview','headers','binary','sources','suite',
                                    'case_fields','measurement_fields')),'different particle setup')
    original,final=[read(p/'pack.json') for p in (old,new)]
    require(original.keys()==final.keys() and set(original['files'])==set(final['files']) and
            len(final['files'])==720 and sha(old/'materials.json')==sha(new/'materials.json') and
            all(sha(old/'dist'/k)==sha(new/'dist'/k) for k in
                ('gfx_roma01.dll','d3d9.dll','overlay.json','candidate.json','manifest.json')),
            'different package contents')
    changed={k for k,v in original['files'].items() if v!=final['files'][k]}
    require(changed==set(MAPS),'unexpected material changes')
    for data,pack,case in zip((original,final),(old,new),controls):
        for k in changed:
            require(data['files'][k]['result']==case['maps'][k]==sha(pack/'gfx_r01'/k)
                    and data['files'][k]['source']==bench['origin'][k],'unverified overlay')
    # Join tests by physical scene, keeping the old and new particle
    # algorithms in separate columns. Avoid averaging unlike thresholds.
    aba=a['measurement_fields'].index('aba16')
    def key(r):
        return tuple(r[:6])
    def counts(row):
        return [row[6],row[7][aba],row[8][aba]]
    def summarise(series):
        return dict(before=sum(x for x,y in series),after=sum(y for x,y in series),
                    lower=sum(y<x for x,y in series),higher=sum(y>x for x,y in series),
                    same=sum(y==x for x,y in series),worst=max(y-x for x,y in series))
    new_rows={key(r):counts(r) for r in b['cases']}
    require(len(new_rows)==len(a['cases'])==len(b['cases'])==144,'different coverage')
    baseline=[counts(r) for r in a['cases']]
    current=[new_rows[key(r)] for r in a['cases']]
    previous=[i for i,n in enumerate(baseline) if n[2]>n[1]]
    require(len(previous)==9,'different risk set')
    def group(indices):
        return [summarise([(baseline[j][i],current[j][i]) for j in indices]) for i in range(3)]
    result=dict(all=group(range(len(current))),previous_nine=group(previous),
                original_risk_delta=[current[j][1]-baseline[j][1] for j in previous])
    outdoor=[]
    for src,root in ((old,old_matrix),(new,new_matrix)):
        items={}
        manifest=read(src/'pack.json')['files']
        for idx,rows in enumerate(matrix.batches(src),1):
            if not any(r['normal']+'.tex' in MAPS for r in rows):
                continue
            folder=root/f'batch-{idx:02d}'
            matrix.verify_inputs(folder,rows,manifest)
            for view in (False,True):
                for v in motion.batch_report(folder,rows,manifest,view):
                    if v['normal']+'.tex' in MAPS:
                        items[(v['diffuse'],view,v['path'])]=[v['base'][0],v['trial'][0]]
        outdoor.append(items)
    left,right=outdoor
    require(len(left)==12 and left.keys()==right.keys() and
            all(left[k][0]==right[k][0] for k in left),'different motion baseline')
    outdoor=[dict(diffuse=k[0],cross=k[1],path=k[2],base=left[k][0],before=left[k][1],
                  after=right[k][1]) for k in sorted(left)]
    require(all(r['after']<=r['before'] for r in outdoor),'directional light regression')
    store(out,dict(schema=1,control=sha(old_ember),next=sha(new_ember),bench=sha(report),
            changed=sorted(changed),retained=len(final['files'])-len(changed),
            particles=result,order=['background','current','sweep'],directional=outdoor,
            summary=sha(new/'materials.json'),package=sha(new/'pack.json')))
    print(result,flush=True)


if __name__=='__main__':
    args=argparse.ArgumentParser(description=__doc__)
    args.add_argument('task',choices=('assemble','reuse','compare'))
    args.add_argument('files',nargs='+',type=lambda x:Path(x).resolve())
    opt=args.parse_args()
    require(os.getenv('ROME_TONE_GUARD')=='active' and lab_suite.idle(),'use tests/tone_checks.py')
    dict(assemble=assemble,reuse=reuse,compare=compare)[opt.task](*opt.files)

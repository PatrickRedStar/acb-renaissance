"""Verify the atlas study. Keep the optional interactive readbacks outside Git."""
import argparse
import base64
import collections
import json
from pathlib import Path
import sys
import numpy as np

HERE=Path(__file__).resolve().parent
ROOT=HERE.parent
sys.path[:0]=[str(HERE),str(ROOT/'tools')]
import matrix_summary as matrix
import motion_summary as motion
import pack_matrix as pack
from atlas_rules import PAIRS, MANIFEST, QUEUE_SHA256, valid
from check_material_pack import layout,decode,outside
from material_bundle import read,sha,shortlist,require


def blocks(mask):
    h,w=mask.shape
    return mask.reshape(h//4,4,w//4,4).any(axis=(1,3))


def protection(key,src,tag,w,h,normal):
    # Independent decoder and conservative interior of the protected set.
    # Measure known band centres, voids, borders and impossible XY.
    bc3=tag=='DXT5'
    image=decode(src,w,h,3 if bc3 else 1)
    if normal:
        region=outside((image[:,:,3 if bc3 else 0].astype(np.int16),image[:,:,1].astype(np.int16)))
    else:
        require(image[:,:,3].min()==255,'Unexpected alpha in atlas')
        region=image[:,:,:3].max(axis=2)<=10
    special=int(region.sum())
    region=blocks(region)
    region[[0,-1],:]=True
    region[:,[0,-1]]=True
    if key=='839bd90c':
        for y in (169,176,219,228,255,288,326,345,372,403,464,495):
            region[y*h//2048,:]=True
    elif key=='f0359df5':
        region[:,w//8]=True
        region[h//8,:]=True
        region[-3:,:]=True
    elif key=='e8a3f3e4':
        region[-3:,:]=True
    return region,special


def audit(key,role,before,after,info):
    a=before.read_bytes()
    b=after.read_bytes()
    require(len(a)==len(b) and a[:20]==b[:20],'Changed layout')
    tag,levels=layout(a[:20])
    off=20
    normal=role=='normal'
    count=collections.Counter()
    for w,h,n in levels:
        src=a[off:off+n]
        dst=b[off:off+n]
        off+=n
        if max(w,h)<=128 or (key in ('f0359df5','e8a3f3e4') and max(w,h)<512):
            require(src==dst,'Changed distant mip')
            count['unchanged_tail']+=1
            continue
        mask,special=protection(key,src,tag,w,h,normal)
        def view(raw):
            return np.frombuffer(raw,np.uint8).reshape(h//4,w//4,-1)
        changed=(view(src)!=view(dst)).any(axis=2)
        require(not (mask&changed).any(),'Changed protected BC block')
        count.update(checked_blocks=mask.size,verified_protected=int(mask.sum()),
                     changed_blocks=int(changed.sum()),outside_xy_pixels=special if normal else 0)
    require(off==len(a) and count['changed_blocks']==info[role+'_blocks'],'Different BC changes')
    require(0<count['verified_protected']<=info[role+'_locked'],'Inconsistent protected area')
    require(count['unchanged_tail']>=1,'Missing far control')
    return dict(count)


def evidence(folder,archive):
    trial=folder/'trial'
    manifest=read(trial/'pack.json')
    b=read(folder/'batch/batch.json')
    qc=read(folder/'qc.json')
    files,rows=shortlist(b,qc)
    require(manifest['lab_only'] and b['lab_only'] and valid(rows) and files==manifest['files']
            and rows==read(trial/'materials.json')['pairs'] and b['inputs']==MANIFEST
            and b['queue']==QUEUE_SHA256,'Unrelated study')
    for base,sources in [(ROOT/'tools',b['atlas_sources']),(ROOT/'tools/reliefpack',b['recipe'])]:
        for name,digest in sources.items():
            require(Path(name).name==name and sha(base/name)==digest,'Recipe mismatch')
    calls=read(archive)
    out=dict(lab_only=True,release_pairs_added=0,files=len(files),pairs=len(rows),
             changed_texels=qc['summary']['changed_pixels'],bytes=sum(v['bytes'] for v in files.values()),
             atlas=b['atlas_sources'],draw_report=sha(archive),materials={},lights={})
    for item in b['items']:
        d=item['diffuse']
        ref=calls['pairs'][d]
        require(ref['frames']==item['frames'] and ref['calls']==sum(ref['ps_vs_calls'].values())==item['calls'],
                'Archive differs')
        result=out['materials'][d]=dict(frames=item['frames'],calls=item['calls'],kind=item['kind'])
        for role in ('diffuse','normal'):
            name=item[role]+'.tex'
            lab=folder/'matrix/batch-01'
            require(sha(trial/'gfx_r01'/name)==sha(lab/'gfx_r01'/name)==files[name]['result']
                    and sha(lab/'gfx_hd'/name)==files[name]['source'],'Unverified atlas')
            result[role]=audit(d,role,lab/'gfx_hd'/name,lab/'gfx_r01'/name,item)
            metrics=next(x for x in qc['files'] if x['file']==name)
            require(all(not lev.get(k,0) for lev in metrics['levels'] for k in
                        ('new_edges','new_wrap_edges','xy_outside_added','mask_flips','opposing_xy')),
                    'New edge, invalid direction or transparency change')
            result[role]['changed_texels']=metrics['changed_pixels']
    require(sum(o[k]['changed_texels'] for o in out['materials'].values()
                for k in ('diffuse','normal'))==out['changed_texels'],'Mismatched texel count')
    images={}
    for light,direction in pack.SUNS.items():
        root=folder if light=='main' else folder.with_name(folder.name+'-'+light)
        source=root/'matrix'
        lab=source/'batch-01'
        prefix='#define SIDE 512\n'+pack.pack_lab.lighting(direction)[0]
        require((lab/'fixture.h').read_text().startswith(prefix),'Unexpected lighting')
        actual=matrix.summary(trial,source)
        require(actual==read(root/'stats.json') and actual['probes']==3072*len(rows)
                and actual['batches']==1 and actual['total']['pairs']==len(rows),'Inconsistent GPU check')
        lit={r['diffuse']:r['lit_changed'] for r in read(lab/'verified.json')['rows']}
        light_info=out['lights'][light]=dict(fixture=sha(lab/'fixture.h'),probes=actual['probes'],
                                            lit=lit,images={},samples=[])
        images[light]={}
        for key in PAIRS:
            ppm=lab/('pair-'+key+'.ppm')
            light_info['images'][key]=sha(ppm)
            raw=ppm.read_bytes()[16:]
            pixels=np.frombuffer(raw,np.uint8).reshape(512,1024,3)
            require(int((pixels[:,:512]!=pixels[:,512:]).any(axis=2).sum())==lit[key],
                    'Readback does not match the recorded pixel count')
            images[light][key]=base64.b64encode(raw).decode()
        for cross,path in ((False,'motion'),(True,'cross')):
            require(motion.summary(trial,source,cross=cross)==read(root/(path+'.json')),'Motion changed')
            for r in motion.batch_report(lab,rows,files,cross=cross):
                light_info['samples'].append(dict(key=r['diffuse'],cross=cross,path=r['path'],
                    before=r['base'][0],after=r['trial'][0],old_peak=r['base'][2],peak=r['trial'][2],
                    added=r['added'],removed=r['removed']))
        require(len(light_info['samples'])==6*len(rows),'Incomplete motion series')
    tests=[r for group in out['lights'].values() for r in group['samples']]
    out['motion']=dict(series=len(tests),samples=len(tests)*motion.SAMPLES,threshold=motion.THRESHOLD,
                       before=sum(r['before'] for r in tests),after=sum(r['after'] for r in tests),
                       fewer=sum(r['after']<r['before'] for r in tests),
                       more=sum(r['after']>r['before'] for r in tests),
                       peak_grew=sum(r['peak']>r['old_peak'] for r in tests))
    return out,images


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('folder',type=Path)
    cli.add_argument('calls',type=Path)
    cli.add_argument('--viewer',type=Path)
    args=cli.parse_args()
    report,images=evidence(args.folder,args.calls)
    if args.viewer:
        target=args.viewer.resolve()
        require(target.suffix=='.html' and not args.viewer.is_symlink() and not target.is_relative_to(ROOT)
                and not any((p/'.git').exists() or (p/'ACBSP.exe').exists() for p in target.parents),
                'Private viewer only')
        template=(ROOT/'tools/atlas_view.html').read_text()
        with target.open('x') as out:
            out.write(template.replace('@@REPORT@@',json.dumps(report,allow_nan=False))
                      .replace('@@IMAGES@@',json.dumps(images)))
        report['viewer_sha256']=sha(target)
    print(json.dumps(report,indent=2,allow_nan=False))

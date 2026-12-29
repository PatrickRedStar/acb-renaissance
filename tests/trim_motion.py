"""Verify the offline GPU sweeps and export aggregates. Keep all pictures local."""
import argparse
import base64
import json
import os
from pathlib import Path
from types import SimpleNamespace
import subprocess
import sys
import zlib

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
import trim_sweep as sw
from trim_sweep import sha,read,require,ROOT
import trim_fit
import mix_light as light
import check_material_pack as qc
import numpy as np

BANDS=['upper','stone','sill']
PATHS=['slide','turn','fade','sun']
D='9f798707'
N='d8486d16.tex'
TEMPLATE=ROOT/'tools/trim_motion.html'
FRAME=320*180*4


def compressed(prior,new):
    a=prior.read_bytes()
    b=new.read_bytes()
    fmt,dims=qc.layout(a[:20])
    require(len(a)==len(b) and a[:20]==b[:20] and fmt=='DXT5','layout')
    pos=20
    results=[]
    for mip,(w,h,size) in enumerate(dims):
        x,y=a[pos:pos+size],b[pos:pos+size]
        pos+=size
        if not 1<=mip<=3:
            require(x==y,'changed top or distant level')
            continue
        row=qc.level_stats(x,y,w,h,fmt,'normal')
        for field in ('new_edges','new_block_edges','new_wrap_edges','xy_outside_added','opposing_xy'):
            require(row[field]==0,'additional '+field)
        old,newer=[qc.decode(data,w,h,3).astype(np.int16) for data in (x,y)]
        mask=((old[:,:,1]!=newer[:,:,1])|(old[:,:,3]!=newer[:,:,3]))
        yy,xx=np.nonzero(mask)
        u,v=xx*256//w,yy*256//w
        require(np.all(((v>=96)&(v<112)&(u>=44)&(u<220))|((v>=132)&(v<188))|
                       ((v>=224)&(v<240)&(u>=8)&(u<248))),'outside mouldings')
        require(len(xx)>0 and np.all(newer[mask,0]>=247) and
                np.all(abs(newer[mask,1]-newer[mask,2])<=14),'normal layout')
        results.append(dict(mip=mip,changed_ag=len(xx),peak_xy_shift=row['peak_xy_shift'],
                            new_edges=row['new_edges'],invalid_added=row['xy_outside_added']))
    require(pos==len(a),'tail')
    return results


def totals(rows):
    a=[x['material'] for x in rows]
    return dict(n=sum(x['covered']['n'] for x in a),ge8=sum(x['covered']['ge8'] for x in a),
                ge16=sum(x['covered']['ge16'] for x in a),strength=sum(x['covered']['sum'] for x in a),
                peak=max(x['covered']['peak'] for x in a),
                geometry_ge8=sum(r['shape']['covered']['ge8'] for r in rows),
                height_ge8=sum(x['depth']['ge8'] for x in a),
                correlated=sum(x['coincident8'] for x in a),edge=sum(x['edge']['n'] for x in a),
                isolated=sum(x['isolated'] for x in a),holes=sum(x['holes'] for x in a))


def score(raw):
    # Both programs are mandatory, with matching neutral readbacks. Count
    # the submitted data only once to avoid doubling the sample size.
    tables=[[r for r in series if r['color'] and r['fit']==fit] for series in raw for fit in (0,1)]
    def merge(field=None,index=None):
        rows=[[r for r in col if field is None or r[field]==index] for col in tables]
        return [totals(col) for col in rows]
    cells=[]
    for a,b,c,d in zip(*tables,strict=True):
        for x,y in [(a,c),(b,d)]:
            require(x['shape']==y['shape'] and x['visible']==y['visible'] and
                    x['nonzero']==y['nonzero'] and x['peak']==y['peak'],'geometry changed on new normal')
        cells.append(dict(grid=b['grid'],band=BANDS[b['band']],path=PATHS[b['path']],
                          ge8=[x['material']['covered']['ge8'] for x in (a,b,c,d)],
                          ge16=[x['material']['covered']['ge16'] for x in (a,b,c,d)]))
    delta=[x['ge8'][3]-x['ge8'][1] for x in cells]
    return dict(total=merge(),path={key:merge('path',i) for i,key in enumerate(PATHS)},
                band={key:merge('band',i) for i,key in enumerate(BANDS)},
                grid={str(n):merge('grid',i) for i,n in enumerate([76,4,200])},
                better=sum(x<0 for x in delta),worse=sum(x>0 for x in delta),
                equal=delta.count(0),cells=cells)


def verify_flat(root,before,after,measure=None):
    results={}
    batches=list(light.m.batches(before))
    require(batches==list(light.m.batches(after)),'different catalog order')
    jobs=light.select_materials(batches,*(read(p/'pack.json')['files'] for p in (before,after)))
    require(len(jobs)==len(jobs[0])==1 and light.mm.key(jobs[0][0])==(D,N[:-4]),'wrong pair')
    row=jobs[0][0]
    if measure:
        require(not root.is_relative_to(ROOT) and not any(root.is_relative_to(p.resolve())
                for p in (before,after,measure.gfx_hd)) and not any((p/f).exists()
                for p in (root,*root.parents) for f in ('.git','ACBSP.exe','ACRSP.exe')),
                'private test directory required')
        require(not any(os.path.lexists(root/d) for d in ('current','calibrate','light')),
                'refusing to overwrite flat controls')
    for name in ('main','reverse','high'):
        folders=([root/'current',root/'calibrate'] if name=='main' else
                 [root/'light'/f'{name}-{suffix}-01' for suffix in ('old','new')])
        tests=[]
        for folder,bundle in zip(folders,[before,after]):
            if measure:
                light.run(folder,bundle,[row],measure,light.m.SUNS[name])
            verify=light.mm.check_inputs(folder,[row],read(bundle/'pack.json')['files'])
            require((folder/'fixture.h').read_text().startswith('#define SIDE 512\n'+
                    light.pack_lab.lighting(light.m.SUNS[name])[0]),'wrong light')
            tests.append((verify,light.m.measurements(folder,[row],verify),
                          light.mix.validate(folder,[light.mm.key(row)])))
        panels,changes=light.compare_materials([row],*tests,folders)
        require(changes[D]['changed']==['normal'] and not changes[D]['mip0_changed'],'wrong map')
        results[name]=panels[D]
    return results


def local_payload(old,new):
    # BGRA straight from the diagnostic shader. Display every eighth
    # measurement. All 65 readbacks per trace contribute to the report.
    images=[]
    streams=[(folder/'sample.bgra').read_bytes() for folder in (old,new)]
    for i in range(12):
        for which,version in [(0,0),(0,1),(1,1)]:
            for t in range(0,17,2):
                start=((2*i+version)*17+t)*FRAME
                frame=streams[which][start:start+FRAME]
                require(len(frame)==FRAME,'incomplete RGB')
                images.append(base64.b64encode(zlib.compress(frame,3)).decode('ascii'))
    return images


def build(root,prior,new,location,measure=None):
    require(os.getenv('ROME_TONE_GUARD')=='active' and sw.lab_suite.idle(),'use tests/tone_checks.py')
    require(not location.exists() and not location.is_symlink() and location.suffix=='.html' and
            not location.resolve().is_relative_to(ROOT) and not any((p/f).exists()
            for p in location.resolve().parents for f in ('.git','ACBSP.exe','ACRSP.exe')),
            'use a fresh local gallery')
    reference=read(ROOT/'docs/moulding-01.json')
    candidate=trim_fit.validate(root/'fit',prior/'gfx_r01')
    require(sha(candidate)==sha(new/'gfx_r01'/N),'different filtered map')
    modules=['dist/d3d9.dll','dist/gfx_roma01.dll','materials.json','gfx_r01/9f798707.tex']
    require(all(sha(prior/f)==sha(new/f) for f in modules),'binary, colour or catalog changed')
    f0,f1=[read(path/'pack.json')['files'] for path in (prior,new)]
    require(f0.keys()==f1.keys() and {k for k in f0 if f0[k]!=f1[k]}=={N},'unexpected replacements')
    header=reference['candidate']
    require(sha(new/'dist/gfx_roma01.dll')==header,'wrong module')
    result=dict(candidate=header,normal=sha(candidate),previous=reference['normal'],colour=reference['colour'],
                fit_source=sha(trim_fit.SOLVER),blocks=read(root/'fit/fit.json')['blocks'],
                changes=compressed(prior/'gfx_r01'/N,candidate),flat=verify_flat(root,prior,new,measure),
                modes=['old mesh','moulding','old mesh + filtered','moulding + filtered'],
                frames=65,geometry_verified_in_city=False,template=sha(TEMPLATE),
                sources={k:sha(HERE/k) for k in sw.SOURCES},traces=[])
    for part,folders in [('primary',('main','refined')),('other',('check','holdout'))]:
        series=[]
        for i,k in enumerate(folders):
            lab=root/k
            meta=read(lab/'verified.json')
            require(meta['sources']==result['sources'] and meta['candidate']==header and
                    meta['part']==part and meta['inputs'][N]==(result['normal'] if i else result['previous'])
                    and meta['inputs']['9f798707.tex']==reference['colour']
                    and meta['inputs']['w_9f798707.tex']==reference['height'],'stale trace')
            require(all(sha(lab/name)==digest for name,digest in {**meta['inputs'],**meta['results']}.items()),
                    'lab changed')
            same={key:v for key,v in meta['inputs'].items() if key!=N}
            require(same==result.setdefault('common',same),'changed shader, executable or launch script')
            result['traces'].append(meta['results']['sweep.jsonl'])
            series.append(sw.verify(lab))
        result[part]=score(series)
    result.pop('common')
    ui=dict(panels=local_payload(root/'main',root/'refined'),rows=result['primary']['cells'][:12],
            summary=[q['ge8'] for q in result['primary']['total']])
    page=TEMPLATE.read_text().replace('@@DATA@@',json.dumps(ui,separators=(',',':')))
    require('@@' not in page and 'https:' not in page and 'http:' not in page,'external dependence')
    with location.open('x') as out:
        out.write(page)
    subprocess.run(['node',HERE/'check_trim_motion.cjs',location],check=True,timeout=60)
    result['viewer']=sha(location)
    (root/'trim-motion-01.json').write_text(json.dumps(result,indent=2,allow_nan=False)+'\n')
    print(ui['summary'],result['changes'])


if __name__=='__main__':
    args=argparse.ArgumentParser(description=__doc__)
    for name in ('root','prior','new','output'): args.add_argument(name,type=Path)
    args.add_argument('--measure-flat',nargs=2,type=Path,metavar=('HD','INVENTORY'),
                      help='Generate six additional D3D9 controls in a fresh run before scoring')
    opt=args.parse_args()
    control=None
    if opt.measure_flat:
        hd,index=opt.measure_flat
        control=SimpleNamespace(gfx_hd=hd.resolve(),inventory=index.resolve())
    build(opt.root.resolve(),opt.prior.resolve(),opt.new.resolve(),opt.output,control)

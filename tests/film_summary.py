"""Verify readbacks, measure the same pixel over time and build a private preview."""
import argparse
import base64
import hashlib
import json
import os
from pathlib import Path
import statistics
import struct
import sys
import zlib

import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parent))
import film_lab as film
from film_lab import check,sha,ROOT

H,W,N=180,320,64
LABELS=('Неподвижная камера','Дневной проход','Вечерние окна','Скользящий угол')
GROUPS={'main':'Основная','other':'Обратный ход','high':'Обратный ход · 1024'}


def png(readback):
    # Store the unmodified RGB bytes of a D3D9 blend readback, no resize.
    check(readback.shape==(H,W,4) and readback.dtype==np.uint8,'image')
    def part(kind,b):
        return struct.pack('>I',len(b))+kind+b+struct.pack('>I',zlib.crc32(kind+b))
    rgb=readback[:,:,2::-1]
    raw=b''.join(b'\0'+row.tobytes() for row in rgb)
    data=(b'\x89PNG\r\n\x1a\n'+part(b'IHDR',struct.pack('>2I5B',W,H,8,2,0,0,0))
          +part(b'IDAT',zlib.compress(raw,1))+part(b'IEND',b''))
    return 'data:image/png;base64,'+base64.b64encode(data).decode()


def counts(y):
    d=np.diff(y,axis=0)
    mag=np.abs(d)
    bounce=(np.sign(d[1:])*np.sign(d[:-1])<0)&(np.abs(y[2:]-y[:-2])<4)
    height=np.minimum(mag[1:],mag[:-1])
    return dict(mean=round(float(y.mean()),5),mean_step=round(float(mag.mean()),6),
                jumps8=int((mag>=8).sum()),jumps32=int((mag>=32).sum()),
                returns8=int((bounce&(height>=8)).sum()),returns16=int((bounce&(height>=16)).sum()),
                edge_x=round(float(np.abs(np.diff(y,axis=2)).mean()),5))


def composite(dry,raw,observed):
    a=raw[:,:,:,3:4].astype(np.int32)
    rgb=dry+((raw[:,:,:,:3]-dry)*a+127)//255
    check((a[:,0]==0).all() and (a[:,-6]>0).all(),'shoreline')
    check(np.array_equal(raw[0,:20,:,3],np.zeros((20,W),dtype='u1')),'dry strip')
    check(np.max(np.abs(rgb[np.r_[0:16,N-1]]-observed[:,:,:,:3]))<=2,'blend parity')
    y=((29*rgb[:,:,:,0]+150*rgb[:,:,:,1]+77*rgb[:,:,:,2]+128)//256).astype(np.int16)
    return y


def one(lab,series,j):
    record=np.memmap(lab/f'view-{j}.raw',dtype='u1',mode='r').reshape(-1,H,W,4)
    observed=np.memmap(lab/f'mix-{j}.raw',dtype='u1',mode='r').reshape(17,2,H,W,4)
    dry=record[0,:,:,:3].astype(np.int32)
    raw=record[1:].reshape(N,2,H,W,4)
    a,b=(composite(dry,raw[:,k],observed[:,k]) for k in (0,1))
    change=np.abs(a-b)
    alpha=raw[:,:,:,:,3]
    outside=(alpha[:,0]==0)!=(alpha[:,1]==0)
    check(not outside.any() and not change[alpha[:,0]==0].any(),'same coverage')
    check((change>=4).any(),'no visible change detected')
    before,after=counts(a),counts(b)
    item=dict(before=before,after=after,changed8=int((change>=8).sum()),
              delta=round(float(change.mean()),6),peak=int(change.max()),
              dry_samples=int((alpha[:,0]==0).sum()),changed_coverage=int(outside.sum()),
              peak_alpha_step=int(np.max(np.abs(alpha[:,0].astype(np.int16)-alpha[:,1]))))
    scene=dict(name=f'{GROUPS[series]} · {LABELS[j]}',start=0,delta=item['delta'],
               before=before['returns8'],after=after['returns8'],
               frames=[[png(frame) for frame in pair] for pair in observed[:16]])
    return item,scene


def summary(root,folder,old,hd,viewer):
    expected,base,new=film.inputs(folder,old,hd)
    check(viewer.suffix=='.html' and not viewer.resolve().is_relative_to(ROOT),'private viewer')
    result=dict(**expected,width=W,height=H,frames=N,groups={},
                shader_sizes=[len(base),len(new)],draws_per_batch=32)
    preview=dict(control=expected['control'],candidate=expected['candidate'],width=W,height=H,scenes=[])
    for series,side in film.SIZES.items():
        lab=root/series
        info=json.loads((lab/'verified.json').read_text())
        check(info['series']==series and info['side']==side and
              all(info[k]==v for k,v in expected.items()),'release')
        check(info['frames']=={key:sha(lab/key) for key in film.results()},'readbacks')
        check(info['inputs']=={key:sha(lab/key) for key in
            (*film.SOURCES,*film.PROGRAMS,'film_d9.h','film_code.h','film.exe')},'inputs')
        check(all(sha(lab/key)==sha(film.HERE/key) for key in film.SOURCES),'sources')
        check(all(sha(lab/key)==sha(folder/'gfx'/key) for key in ('film_d9.h','film_code.h')),'headers')
        check(all(sha(lab/key)==val for key,val in info['maps'].items()),'local maps')
        check((lab/'base.bin').read_bytes()==base and (lab/'glaze.bin').read_bytes()==new,'programs')
        evidence={k:v for k,v in info['inputs'].items() if k!='film.exe'}
        check(result.setdefault('fixture',evidence)==evidence,'different fixture')
        costs=film.verify(lab)
        gpu=[dict(n=len(samples),median=round(statistics.median(samples),5),
                  min=min(samples),max=max(samples)) if samples else None for samples in costs]
        views=[one(lab,series,j) for j in range(4)]
        rows=[v[0] for v in views]
        preview['scenes'].extend(views[j][1] for j in (3,1,0,2))
        sums={key:[sum(row[v][key] for row in rows) for v in ('before','after')]
              for key in ('returns8','returns16','jumps8','jumps32')}
        result['groups'][series]=dict(side=side,paths=rows,gpu_us=gpu,totals=sums)
    template=(ROOT/'tools/film_view.html').read_text()
    check(template.count('@@DATA@@')==1,'template')
    html=template.replace('@@DATA@@',json.dumps(preview,ensure_ascii=False,allow_nan=False,separators=(',',':')))
    viewer.write_text(html)
    result['viewer_sha256']=hashlib.sha256(html.encode()).hexdigest()
    return result


if __name__=='__main__':
    check(os.environ.get('ACB_FILM_GUARD')=='active','use tools/pack_guard.py film-summary')
    cli=argparse.ArgumentParser(description=__doc__)
    for key in ('root','folder','old','hd','viewer'):
        cli.add_argument(key,type=Path)
    print(json.dumps(summary(**vars(cli.parse_args())),indent=2,allow_nan=False))

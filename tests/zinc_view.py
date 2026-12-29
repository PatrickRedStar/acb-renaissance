"""Bundle losslessly compressed RGB readbacks in one offline page, outside Git."""
import argparse
import base64
import hashlib
import json
from pathlib import Path
import sys
import subprocess
import zlib

HERE=Path(__file__).resolve().parent
sys.path.insert(0,str(HERE))
from zinc_lab import m,mix,describe

ROOT=HERE.parent
DOC=ROOT/'docs'


def generate(lab,dest):
    current=m.read(DOC/'zinc-01.json')
    replay=m.read(DOC/'zinc-replay-01.json')
    m.check(current['fit']==m.sha(DOC/'zinc-fit-01.json')==replay['fit'] and
            current['planes']==m.sha(lab/'planes.rgb') and current['raw']==m.sha(lab/'zinc.jsonl') and
            current==m.read(lab/'zinc-01.json'),'Different measurements')
    records=mix.read(lab,'zinc.jsonl')
    m.check(all(current[k]==v for k,v in describe(records).items()),'Changed response statistics')
    rows=[[] for _ in range(16)]
    for r in records:
        if r['channel']==2 and r['path'] not in (3,7):
            rows[4*r['light']+r['view']].append([s[0] for s in r['stats']])
    m.check(all(len(q)==6 for q in rows),'Different sweeps')
    buffers,index,lookup=[],[],{}
    with (lab/'planes.rgb').open('rb') as src:
        for i in range(384):
            raw=src.read(512*128*3)
            m.check(len(raw)==512*128*3,'Incomplete readback')
            key=hashlib.sha256(raw).digest()
            if key not in lookup:
                lookup[key]=len(buffers)
                buffers.append(base64.b64encode(zlib.compress(raw,6)).decode('ascii'))
            index.append(lookup[key])
        m.check(not src.read(1),'Extra image')
    for s in range(16):
        m.check(index[24*s+1]==index[24*s+2],'Top level moved')
        if s%4!=2:
            m.check(len(set(index[24*s+21:24*s+24]))==1,'Far level moved')
    base=current['active']['vs_initial']
    data=dict(levels=current['levels'],rows=rows,index=index,buffers=buffers)
    page=(ROOT/'tools/zinc_view.html').read_text()
    for key,value in dict(better=base['better'],worse=base['worse'],
             replay=sum(r['filtered'][0]<r['initial'][0] for r in replay['sweeps']),
             data=json.dumps(data,ensure_ascii=True,separators=(',',':'))).items():
        page=page.replace('@@'+key+'@@',str(value))
    m.check('@@' not in page and 'https:' not in page and 'http:' not in page,'Unsafe standalone page')
    m.check(not dest.is_symlink() and dest.suffix=='.html' and
            not dest.resolve().is_relative_to(ROOT) and not any((d/'.git').exists() or
            (d/'ACBSP.exe').exists() or (d/'ACRSP.exe').exists() for d in dest.resolve().parents),
            'Use a separate local gallery outside the game')
    with dest.open('x',encoding='utf-8') as out:
        out.write(page)
    return dict(schema=1,lab_only=True,frames=len(index),distinct=len(buffers),
                source=m.sha(DOC/'zinc-01.json'),replay=m.sha(DOC/'zinc-replay-01.json'),
                template=m.sha(ROOT/'tools/zinc_view.html'),viewer=m.sha(dest))


if __name__=='__main__':
    arg=argparse.ArgumentParser(description=__doc__)
    arg.add_argument('lab',type=Path)
    arg.add_argument('output',type=Path)
    arg.add_argument('--verify',type=Path)
    args=arg.parse_args()
    if args.verify:
        data=m.read(args.verify)
        m.check(data['viewer']==m.sha(args.output) and data['template']==m.sha(ROOT/'tools/zinc_view.html')
                and data['source']==m.sha(DOC/'zinc-01.json') and data['replay']==m.sha(DOC/'zinc-replay-01.json'),
                'Different gallery')
        subprocess.run(['node',HERE/'check_zinc_view.cjs',args.output,args.lab],check=True,timeout=120)
    else:
        print(json.dumps(generate(args.lab,args.output),indent=2))

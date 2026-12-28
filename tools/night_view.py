"""Create a local status page using the matching lab evidence and owner gallery."""
import argparse
from datetime import datetime
import hashlib
from html import escape
import json
from pathlib import Path
import re
from zoneinfo import ZoneInfo

ROOT=Path(__file__).resolve().parents[1]
def latest(name):
    files=sorted((ROOT/'docs').glob(name+'-[0-9][0-9].json'))
    return json.loads(files[-1].read_text())
def data(name):
    return json.loads((ROOT/'docs'/(name+'.json')).read_text())
def num(n):
    return f'{n:,}'.replace(',',' ')
def delta(path):
    a=path['base']['count']
    b=path['trial']['count']
    if path['repeat_changed'] or a<=0:
        raise ValueError('Unstable motion fixture')
    return f'{100*(b-a)/a:+.1f} %'.replace('-', '−').replace('.', ',')
def render(where,bundle):
    bench=latest('bench')
    mesh=latest('mesh-time')
    gaps=latest('gaps')
    dll='gfx_roma01.dll'
    sha=lambda file:hashlib.sha256(file.read_bytes()).hexdigest()
    h=sha(bundle/'dist'/dll)
    if not (h==sha(ROOT/'dist'/dll)==mesh['candidate']==bench['candidate']==gaps['module_sha256']):
        raise ValueError('Evidence is for different releases')
    if sha(bundle/'dist'/'d3d9.dll')!=gaps['proxy_sha256'] or not gaps['telemetry']['ok']:
        raise ValueError('Proxy check failed')
    batch=data('material-checks')['batch']
    motion=data('motion-after')
    cross=data('motion-cross')
    if not (batch==json.loads((bundle/'materials.json').read_text())['summary']
            and motion['pairs']==cross['pairs']==batch['pairs']):
        raise ValueError('Pack changed')
    if where.is_relative_to(ROOT) or not (where/'210433.jpg').is_file():
        raise ValueError('Expected the private reference gallery')
    links=[('rtrim','Сравнить рельеф отделки руин'),('fronton','Повернуть свет на фронтоне'),('meadow','Сравнить геометрию растений'),('materials','Сравнить материалы'),
           ('motion','Найти мерцание по ключу'),
           ('lights','Посмотреть смену огней'),('panels','Проверить глубину дверей'),
           ('eaves','Проверить свес крыши'),('index','Открыть архив y6')]
    if not all((where/(k+'.html')).is_file() for k,_ in links):
        raise ValueError('Missing local reports')
    grid=''.join(f'<a href="{k}.html">{caption} <span>↗</span></a>' for k,caption in links)
    rows=''
    for p,label in [('near','Вблизи'),('mid','Средняя дистанция'),('mip','Смена уровней')]:
        a,b=[x['paths'][p] for x in [motion,cross]]
        rows+=f'<tr><td>{label}</td><td>{delta(a)}</td><td>{delta(b)}</td></tr>'
    stamp=datetime.now(ZoneInfo('Europe/Moscow')).strftime('%d.%m.%Y · %H:%M МСК')
    count=len(set(x['key'] for x in mesh['fixtures'].values()))
    pauses=len(gaps['telemetry']['pauses'])
    tested=data('architecture-lab')['colour']['pairs']+data('architecture-extra')['pairs']
    assembly=f'{num(batch["files"])} карт · {num(batch["pairs"])} пар'
    arguments=dict(stamp=stamp,assembly=assembly,count=count,shots=len(bench['fixtures']),
                   package=h[:12],lab=tested,seen=batch['observed'],pauses=pauses,
                   chunks=mesh['chunks']['n'],p95=str(round(mesh['chunks']['p95_ms'],3)).replace('.',','))
    template=(ROOT/'tools/night_view.html').read_text()
    for key,value in dict(arguments,rows=rows,grid=grid).items():
        template=template.replace('@@'+key+'@@',str(value) if key in ['rows','grid'] else escape(str(value)))
    if '@@' in template:
        raise ValueError('Unresolved placeholder')
    return template

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('gallery',type=Path)
    cli.add_argument('bundle',type=Path)
    args=cli.parse_args()
    target=args.gallery.resolve(strict=True)
    doc=render(target,args.bundle)
    page=target/'progress.html'
    if page.exists() and not page.read_text().startswith('<!doctype html><!-- Rome progress -->'):
        raise ValueError('Unknown file')
    for href in re.findall(r'(?:src|href)="([^"]+)"',doc):
        if not (target/href).is_file():
            raise ValueError('Broken local link '+href)
    temp=target/'.progress.new'
    with temp.open('x') as out:
        out.write(doc)
    temp.replace(page)
    print('Updated',page.name)

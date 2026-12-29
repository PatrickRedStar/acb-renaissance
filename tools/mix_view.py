#!/usr/bin/env python3
"""Build a self-contained two-material readback comparison from verified batches."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tests'))
import mix_summary as m

PAIRS = {('0567e7f1','aa5cbaed'):'Дверь', ('b1ac1478','de07949b'):'Карниз'}
VIEWS = ('По центру','Поперёк','Под углом')
PATHS = ('Вблизи','Средний план','Смена mip')
MODES = {3:'Обе карты', 1:'Только цвет', 2:'Только нормали'}


def read(root):
    folder = root/'mix-01'
    def raw(name):
        p = folder/name
        m.check(p.is_file() and not p.is_symlink() and p.stat().st_size < 2**21, 'Invalid '+name)
        return p.read_bytes()
    stamp = json.loads(raw('verified-mix.json'), object_pairs_hook=m.unique)
    for field, name in [('inputs','inputs.json'),('motion','mix.jsonl'),('shots','pack-results.jsonl')]:
        m.check(sha256(raw(name)).hexdigest()==stamp[field], 'Verification failed for '+name)
    doc = json.loads(raw('inputs.json'), object_pairs_hook=m.unique)
    cases = doc['cases']
    m.check(stamp['schema']==1 and stamp['rows']==len(cases)*9 and stamp['probes']==3072*len(cases)
            and doc['side']==512, 'Invalid batch size')
    pairs, signatures = [], {}
    for case in cases:
        keys, sig = [], [doc['layer_sha256']]
        for role in ('diffuse','normal'):
            item = case[role]
            keys.append(item['key'])
            m.check(item['role']==role and re.fullmatch('[a-f0-9]{64}',item['original_sha256']),
                    'Invalid map identity')
            sig.append(tuple(item[k] for k in ('width','height','format','levels','original_sha256')))
        pairs.append(tuple(keys))
        signatures[pairs[-1]]=sig
    rows = m.validate(folder,pairs)
    m.check(PAIRS.keys() <= signatures.keys(), 'Missing door or cornice')
    return {p:(signatures[p],[r['stats'] for r in rows if (r['diffuse'],r['normal'])==p]) for p in PAIRS}


def compare(old, new):
    a,b = read(old),read(new)
    result = {}
    for key in PAIRS:
        m.check(a[key][0]==b[key][0], 'Different source maps')
        rows = list(zip(a[key][1],b[key][1],strict=True))
        m.check(all(x[0]==y[0] for x,y in rows), 'Different y9 results')
        result[key]=rows
    return result


def total(rows, mode):
    data = [(x[0],x[mode],y[mode]) for x,y in rows]
    return [(sum(r[0] for r in col),sum(r[1] for r in col),max(r[2] for r in col))
            for col in zip(*data)]


def num(n):
    return f'{n:,}'.replace(',',' ')


def signed(n):
    return ('+' if n>0 else '−' if n<0 else '')+num(abs(n))


def card(key,rows,mode):
    sums = total(rows,mode)
    before,after = sums[1][0],sums[2][0]
    change = signed(after-before)
    if before and before!=after:
        change += f' · {(after-before)*100/before:+.1f} %'.replace('-', '−').replace('.',',')
    peak = max(1,*(v[0] for v in sums))
    bars = []
    for (count,amp,high),label,cls in zip(sums,('Исходные y9','До фильтра','После фильтра'),('base','old','new')):
        mean = f'{amp/(len(rows)*m.SAMPLES):.4f}'.replace('.',',')
        bars.append(f'<div class="bar {cls}"><span>{label}</span><i><b style="width:{count*100/peak:.4f}%"></b></i>'
                    f'<strong>{num(count)}</strong><span>{mean}</span><span>{high}</span></div>')
    body = ''
    for i,(x,y) in enumerate(rows):
        if not i%3:
            body += '<tr><th colspan="5" class="view">'+VIEWS[i//3]+'</th></tr>'
        diff = y[mode][0]-x[mode][0]
        color = 'good' if diff<0 else 'bad' if diff else 'muted'
        body += (f'<tr><th>{PATHS[i%3]}</th><td>{num(x[0][0])}</td><td>{num(x[mode][0])}</td>'
                 f'<td>{num(y[mode][0])}</td><td class="{color}">{signed(diff)}</td></tr>')
    cls='good' if after<before else 'bad' if after>before else 'muted'
    return f'''<article><div class="flex"><h2>{PAIRS[key]}</h2><strong class="{cls}">{change}</strong></div>
<small>{key[0]} · {key[1]}</small>
<div class="bar head"><span>Вариант</span><i></i><span>События</span><span>Средняя</span><span>Пик</span></div>
{''.join(bars)}
<table><thead><tr><th>Траектория</th><th>y9</th><th>До</th><th>После</th><th>Сдвиг</th></tr></thead>
<tbody>{body}</tbody></table></article>'''


PAGE = """<!doctype html>
<html lang="ru"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none';style-src 'unsafe-inline';base-uri 'none';form-action 'none'">
<title>Мерцание материалов · Дверь и карниз</title>
<style>
:root{color-scheme:dark;--muted:#aec0c1;--line:#354445;--good:#66dfc8;--gold:#ffbd75}
*{box-sizing:border-box}body{margin:0;color:#f3f4ee;background:radial-gradient(ellipse at 87% -10%,#203636,transparent 45rem),#101516;
font:16px/1.5 system-ui,sans-serif;font-variant-numeric:tabular-nums}main{max-width:1180px;padding:46px 24px;margin:auto}
h1,h2,p{margin:0}h1{font-size:clamp(30px,4vw,48px);letter-spacing:-.04em}h2{font-size:26px}
p{color:var(--muted);max-width:85ch;margin:10px 0 20px}small,.muted,.head{color:var(--muted)}
.kicker,.view{letter-spacing:.11em;text-transform:uppercase;font:bold 12px/1.6 system-ui;color:var(--gold)}
input{position:absolute;opacity:0;width:1px;height:1px}label{display:inline-block;background:#1a2627;padding:9px 16px;
border-radius:8px;cursor:pointer;margin:0 6px 6px 0;font-weight:600}input:checked+label{background:var(--good);color:#112628}
input:focus-visible+label{outline:2px solid white;outline-offset:3px}label:hover{box-shadow:inset 0 0 0 1px var(--good)}
section{display:none;margin:17px 0 28px;gap:18px;grid-template-columns:repeat(2,minmax(0,1fr))}
#m1:checked~.m1,#m2:checked~.m2,#m3:checked~.m3{display:grid}
article{background:#172021;border:1px solid var(--line);border-radius:16px;padding:22px}
.flex{display:flex;align-items:center;justify-content:space-between;gap:6px;flex-wrap:wrap}
.flex strong{font-size:20px}.good,.new{color:var(--good)}.bad{color:#ffa182}.old{color:var(--gold)}.base{color:#bdcdd5}
.bar{display:grid;align-items:center;grid-template-columns:8em 1fr 4.7em 4.6em 2em;gap:8px;
font-size:14px;text-align:right;padding:5px 0}.bar span:first-child{text-align:left}
.head{margin-top:16px}.bar:not(.head) i{border-radius:3px;background:#283536;display:block;height:10px}
i b{display:block;height:100%;border-radius:3px;background:currentColor}table{width:100%;border-collapse:collapse;font-size:15px;margin-top:18px}
th,td{text-align:right;font-weight:500;border-bottom:1px solid #293638;padding:6px 0 6px 4px}
th:first-child{text-align:left;padding-left:0}thead{color:var(--muted)}.view{padding-top:16px;border:0}
footer{padding-top:16px;border-top:1px solid var(--line)}footer p{font-size:15px;max-width:100ch}
@media(max-width:980px){section{grid-template-columns:1fr}main{max-width:660px}}
@media(max-width:500px){main{padding:24px 10px}article{padding:12px}.bar,table{font-size:12px}.bar{gap:4px;grid-template-columns:7.8em 1fr 4.5em 4.5em 2em}
label{font-size:12px;padding:8px 7px;margin-right:3px}.flex strong{font-size:16px}h2{font-size:22px}}
</style>
<main><div class="kicker">Стенд D3D9 · 02 материала</div>
<h1>Как фильтр меняет мерцание</h1>
<p>Сравниваем исходные карты y9 и две версии мода на одной плоскости. В каждом опыте вторая карта остаётся исходной, если выбрана только одна. Сдвиг показывает разницу между версиями мода после и до фильтрации.</p>
@@CONTROLS@@
@@PANELS@@
<footer><h2>Как читать результаты</h2>
<p>Событие — яркость одного пикселя сначала растёт, затем падает или наоборот. Оба скачка должны быть не меньше 8 единиц из 255. Меньший из них задаёт амплитуду. Средняя учитывает все пробы, включая нулевые и слабые. Пик — самая большая амплитуда.</p>
<p>В каждом из девяти опытов проверены три тройки из пяти кадров по 256 × 256 пикселей. Всего 1 769 472 пробы на материал и вариант. В таблицах указано число событий. Шкала полос своя для каждого материала. Средний план использует более грубую текстуру, а при смене mip камера неподвижна и меняется уровень детализации.</p>
<p>Это измерения на плоскости при фиксированном освещении. Они не показывают, как часто игрок заметит мерцание на улицах. Эффекты цвета и нормалей могут пересекаться, складывать их нельзя.</p></footer></main></html>"""


def render(data):
    controls,panels = '', ''
    for mode,label in MODES.items():
        attr = ' checked' if mode==3 else ''
        controls += f'<input type="radio" name="mix" id="m{mode}"{attr}><label for="m{mode}">{label}</label>'
        panels += f'<section class="m{mode}">'+''.join(card(key,data[key],mode) for key in PAIRS)+'</section>'
    return PAGE.replace('@@CONTROLS@@',controls).replace('@@PANELS@@',panels)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('old','new','output'):
        parser.add_argument(name,type=Path)
    args = parser.parse_args()
    html = render(compare(args.old,args.new))
    with args.output.open('x',encoding='utf-8') as f:
        f.write(html)

#!/usr/bin/env python3
"""Build a self-contained Russian comparison of two D3D9 motion matrices."""
import argparse
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tests'))
import pack_matrix as m
import motion_summary as motion


KINDS = {
    'tile': 'Черепица', 'ground': 'Покрытие', 'masonry': 'Кладка',
    'stone': 'Камень', 'marble': 'Мрамор', 'wood': 'Дерево', 'plaster': 'Штукатурка',
    'metal': 'Металл', 'profile': 'Рельеф', 'contour': 'Контур', 'ceramic': 'Керамика',
}
LABELS = {'near': 'Ближний план', 'mid': 'Средний план', 'mip': 'Смена mip-уровня'}


def load(bundle, root):
    motion.parse(motion.read(bundle/'materials.json'))
    files = motion.parse(motion.read(bundle/'pack.json'))['files']
    groups = list(m.batches(bundle))
    expected = {f'batch-{i:02d}' for i in range(1, len(groups)+1)}
    m.check(root.is_dir() and not root.is_symlink() and
            {p.name for p in root.glob('batch-*')} == expected, 'Incomplete or extra matrix batches')
    records = {}
    for i, pairs in enumerate(groups, 1):
        lab = root/f'batch-{i:02d}'
        # This checks both per-map source and result hashes against the input
        # manifest, the verified rows and the exact order of the three runs.
        rows = list(motion.batch_report(lab, pairs, files))
        cases = motion.parse(motion.read(lab/'inputs.json'))['cases']
        for pair, case in zip(pairs, cases, strict=True):
            key = pair['diffuse']
            m.check(pair['kind'] in KINDS, 'Unknown material category')
            signature = []
            for role in ('diffuse', 'normal'):
                data = case[role]
                m.check(data['role'] == role and data['key'] == pair[role], 'Wrong map role or key')
                m.check(data['format'] in {'DXT1', 'DXT5'}, 'Wrong source format')
                for field in ('width', 'height'):
                    motion.integer(data[field], 8192, 1)
                motion.integer(data['levels'], 15, 2)
                signature.append(tuple(data[k] for k in ('key', 'original_sha256', 'width',
                                                          'height', 'format', 'levels')))
            records[key] = dict(normal=pair['normal'], kind=pair['kind'], seen=bool(pair['frames']),
                                signature=signature, paths={})
        for row in rows:
            records[row['diffuse']]['paths'][row['path']] = row
    return records


def compare(base_bundle, base_matrix, final_bundle, final_matrix):
    old = load(base_bundle, base_matrix)
    new = load(final_bundle, final_matrix)
    shared = sorted(old.keys() & new.keys())
    m.check(shared, 'No shared materials')
    rows = []
    for key in shared:
        a, b = old[key], new[key]
        m.check(a['signature'] == b['signature'], 'Different source maps for ' + key)
        m.check(a['kind'] == b['kind'] and a['seen'] == b['seen'], 'Different classification for ' + key)
        counts = {}
        for path in motion.PATHS:
            left, right = a['paths'][path], b['paths'][path]
            m.check(left['base'] == right['base'], f'Original motion differs for {key} {path}')
            counts[path] = [left['base'][0], left['trial'][0], right['trial'][0]]
        rows.append(dict(diffuse=key, normal=a['normal'], kind=a['kind'], seen=a['seen'], counts=counts))
    return dict(before=len(old), after=len(new), rows=rows)


def card(path):
    meters = ''.join(f'<span class="meter {css}"><span>{title}</span>'
                     '<span class="track"><i></i></span><b>0</b></span>'
                     for css, title in [('original', 'Исходные карты'), ('before', 'До фильтра'),
                                        ('after', 'После фильтра')])
    return (f'<button type="button" class="card" data-path="{path}" aria-pressed="false">'
            f'<span class="cap">{LABELS[path]}<strong></strong></span>{meters}</button>')


def material(r):
    # All user-facing strings come from fixed labels, validated hex keys or integers.
    d, n = r['diffuse'], r['normal']
    attrs = ' '.join(f'data-{key}="'+' '.join(map(str, r['counts'][key]))+'"' for key in motion.PATHS)
    seen = '<span class="seen" title="Есть в записях привязок" aria-label="Есть в записях"></span>' if r['seen'] else ''
    return f'''<tr data-d="{d}" data-n="{n}" data-seen="{int(r['seen'])}" {attrs}>
  <th scope="row"><a href="materials.html#{d}">{KINDS[r['kind']]} {seen}<span class="arrow">↗</span>
  <small>{d} · {n}</small></a></th>
  <td class="plot"><svg viewBox="0 0 94 32" aria-hidden="true"><polyline/>
    <circle cx="7" r="3.6" class="original"/><circle cx="47" r="3.6" class="before"/>
    <circle cx="87" r="3.6" class="after"/></svg></td>
  <td class="original"></td><td class="before"></td><td class="after"></td><td></td><td></td></tr>'''


PAGE = '''<!doctype html>
<html lang="ru"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; base-uri 'none'; form-action 'none'">
<title>Мерцание материалов · Стенд D3D9</title>
<style>
:root{color-scheme:dark;--bg:#101516;--panel:#172021;--line:#303d3f;--soft:#aabbbd;--ink:#f3f4ee;
--teal:#66dfc8;--gold:#ffbd75;--neutral:#b5c5ce;--warn:#ffa182}
*{box-sizing:border-box}body{margin:0;background:radial-gradient(ellipse at 87% -10%,#203636,transparent 45rem),var(--bg);
color:var(--ink);font:15px/1.48 system-ui,sans-serif;font-variant-numeric:tabular-nums}
main{max-width:1220px;margin:auto;padding:36px 32px 64px}header,.cap,.tools,.details,.headline{display:flex;align-items:center;justify-content:space-between;gap:12px}
header{border-bottom:1px solid var(--line);padding-bottom:18px;color:var(--soft);font-size:13px;flex-wrap:wrap}
.brand{display:flex;align-items:center;gap:12px;color:var(--teal);font-weight:680;letter-spacing:1.9px;font-size:12px}
h1,h2,p{margin:0}h1{font-size:clamp(30px,4vw,47px);letter-spacing:-.043em;font-weight:625;margin:30px 0 6px;line-height:1.2}
h2{font-size:22px;font-weight:630;letter-spacing:-.02em}p,.details{color:var(--soft)}.intro{max-width:860px;font-size:16px}
.cards{margin-top:27px;display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:14px}
button,select,input{font:inherit;color:inherit}button,select,.toggle{cursor:pointer}
.card{background:var(--panel);border:1px solid var(--line);border-radius:16px;text-align:left;padding:19px 18px 18px}
.card:hover{border-color:#638584}.card[aria-pressed=true]{border-color:var(--teal);background:linear-gradient(130deg,#203433,#172122)}
.cap{font-weight:650;font-size:17px;line-height:1.25;margin-bottom:22px;gap:5px}.cap strong{font-size:14px;font-weight:650;white-space:nowrap}
.meter{display:grid;grid-template-columns:110px 1fr minmax(68px,max-content);gap:10px;align-items:center;font-size:13px;margin-top:12px}
.meter b{font-size:16px;line-height:1.2;font-weight:600;text-align:right}.track{background:#324041;height:6px;border-radius:4px;overflow:hidden}
.track i{display:block;background:currentColor;height:100%;border-radius:4px}
.original{color:var(--neutral)}.before{color:var(--gold)}.after,.down{color:var(--teal)}.up{color:var(--warn)}.same{color:var(--soft)}
.details{font-size:13px;margin:12px 0 33px;flex-wrap:wrap}.headline{margin-bottom:14px;flex-wrap:wrap}.headline output{color:var(--soft);font-size:14px}
.tools{margin:0 0 14px;flex-wrap:wrap}.tools input[type=search],select{border:1px solid #3b4b4d;border-radius:9px;background:#151d1f;padding:10px 13px;font-size:14px;min-height:44px}
.tools input[type=search]{flex:1;min-width:215px}.tools input::placeholder{color:#97aaad}.toggle{font-size:14px;display:flex;align-items:center;gap:6px;padding:8px}
input[type=checkbox]{accent-color:var(--teal);width:17px;height:17px}*:focus-visible{outline:2px solid var(--gold);outline-offset:3px}
.scroll{overflow:auto;max-height:68vh;border:1px solid var(--line);border-radius:13px}
table{width:100%;border-spacing:0;font-size:15px;white-space:nowrap}
td,th{padding:13px 15px;text-align:right;border-bottom:1px solid var(--line);font-weight:530}
thead th{background:#202b2d;position:sticky;top:0;z-index:1;font-size:13px;color:var(--soft);font-weight:600}
th:first-child{text-align:left}tbody th{width:215px}tbody tr:last-child>*{border-bottom:0}tbody tr:hover{background:#1b282a}
a{color:var(--ink);text-decoration:none;display:block;font-weight:600}a:hover,.arrow{color:var(--teal)}.arrow{padding-left:6px;font-size:14px}
small{display:block;color:var(--soft);font:12px/1.5 ui-monospace,monospace;letter-spacing:.02em;margin-top:2px}
.seen{display:inline-block;width:6px;height:6px;background:var(--teal);border-radius:50%;vertical-align:middle;margin-left:4px}
.plot{width:115px;text-align:center}.plot svg{width:94px;display:block;margin:auto}.plot polyline{stroke:#788c8f;stroke-width:1.5;fill:none}.plot circle{fill:currentColor}
#empty{text-align:center;padding:35px;color:var(--soft)}.key{margin-top:14px;font-size:13px}
footer{margin-top:34px;border-top:1px solid var(--line);padding-top:20px;display:grid;grid-template-columns:1fr 1fr;gap:25px;font-size:14px}
footer b{display:block;margin-bottom:6px;color:var(--ink);font-weight:600}
@media(max-width:1000px){.meter{grid-template-columns:1fr auto}.track{display:none}.cap{font-size:15px;flex-wrap:wrap}.card{padding:15px}.cards{gap:9px}}
@media(max-width:740px){main{padding:22px 15px}.cards,footer{grid-template-columns:1fr}.cap{margin-bottom:9px;font-size:17px}
.meter{margin-top:7px;grid-template-columns:106px 1fr minmax(64px,max-content)}.track{display:block}.tools select,.tools input[type=search]{width:100%}
.details{margin-bottom:25px}.toggle{padding:2px 0}.scroll{border-radius:10px}td,th{padding:10px 12px}.intro{font-size:15px}}
</style></head>
<body><main>
<header><div class="brand"><svg width="37" height="23" viewBox="0 0 37 23" aria-hidden="true">
<path d="M1 13H8L12 3 19 21 24 6 28 13H36" fill="none" stroke="currentColor" stroke-width="2" stroke-linejoin="round"/></svg>СТЕНД D3D9</div>
<div>Общие пары <b>@PAIRS@</b>　·　До фильтра @OLD@　·　После @NEW@</div></header>
<h1>Мерцание материалов</h1>
<p class="intro">Сколько раз яркость пикселя на тестовой плоскости резко менялась на один кадр. Меньшее число означает меньше таких событий в этом тесте.</p>
<section class="cards" aria-label="Траектории стенда">@CARDS@</section>
<div class="details"><span>Проценты показывают изменение после фильтра относительно версии до него.</span>
<span id="sample"></span></div>
<section><div class="headline"><h2 id="heading"></h2><output id="count" aria-live="polite"></output></div>
<div class="tools">
<input type="search" id="query" placeholder="Поиск по ключу цвета или нормали" aria-label="Поиск по ключу карты" autocomplete="off" spellcheck="false">
<label class="toggle"><input type="checkbox" id="observed">Только встреченные</label>
<select id="sort" aria-label="Сортировка">
<option value="growth">Наибольший рост после фильтра</option>
<option value="drop">Наибольшее снижение после фильтра</option>
<option value="excess">Превышение исходного уровня</option>
<option value="amount">Больше событий после фильтра</option>
<option value="key">По ключу цвета</option></select></div>
<div class="scroll"><table aria-label="Число событий по материалам">
<thead><tr><th>Материал</th><th class="plot">Сравнение</th><th class="original">Исходные</th><th class="before">До фильтра</th>
<th class="after">После фильтра</th><th>Изменение</th><th>К исходным</th></tr></thead>
<tbody id="data">@ROWS@</tbody></table>
<div id="empty" hidden>Подходящих пар нет</div></div>
<p class="key">Слева направо — ключи цвета и нормали. <span class="seen"></span> Пара встречалась в записи привязок.
Три точки показывают число событий от нуля до максимума в этой строке. Изменение равно разности между значениями после фильтра и до него.</p></section>
<footer><p><b>Как устроен замер</b>Пять кадров образуют три перекрывающиеся тройки. Событие засчитывается, если средний кадр ярче обоих соседей или темнее обоих минимум на 8 единиц из 255. В каждой тройке проверяется центральная область 256 × 256 пикселей.</p>
<p><b>Границы сравнения</b>На двух дистанциях движется изображение материала, в третьем тесте меняется уровень детализации текстуры. Для каждой пары совпали хеши исходных карт и исходные измерения. Этот тест сам по себе не доказывает наличие или отсутствие мерцания на улицах города.</p></footer>
<noscript>Для расчёта сводки в локальном отчёте нужен JavaScript.</noscript>
</main><script>
const $=id=>document.getElementById(id);
const paths=[...document.querySelectorAll('.card')];
const rows=[...$('data').rows].map(el=>({
  el,d:el.dataset.d,n:el.dataset.n,seen:el.dataset.seen==='1',
  values:Object.fromEntries(paths.map(c=>[c.dataset.path,el.dataset[c.dataset.path].split(' ').map(Number)]))
}));
const fmt=new Intl.NumberFormat('ru-RU');
const pct=new Intl.NumberFormat('ru-RU',{maximumFractionDigits:1,minimumFractionDigits:1});
const signed=x=>x>0?'+'+fmt.format(x):x<0?'−'+fmt.format(-x):'0';
const tone=x=>x>0?'up':x<0?'down':'same';
const score={growth:a=>a[2]-a[1],drop:a=>a[1]-a[2],excess:a=>a[2]-a[0],amount:a=>a[2],key:()=>0};
let active='near';
function redraw(){
  const search=$('query').value.toLowerCase().trim().replace(/^(?:0x|#)/,'');
  const shown=rows.filter(r=>(!$('observed').checked||r.seen)&&(r.d.includes(search)||r.n.includes(search)));
  for(const card of paths){
    const key=card.dataset.path;
    card.setAttribute('aria-pressed',String(key===active));
    if(key===active) $('heading').textContent=card.querySelector('.cap').firstChild.textContent;
    const totals=[0,0,0];
    for(const r of shown) r.values[key].forEach((v,i)=>totals[i]+=v);
    const [,a,b]=totals,delta=card.querySelector('strong');
    delta.className=tone(b-a);
    delta.textContent=!a?'—':a===b?'0 %':(b>a?'+':'−')+
      (Math.abs(b-a)*100/a<.05?'<0,1':pct.format(Math.abs(b-a)*100/a))+' %';
    const max=Math.max(1,...totals);
    card.querySelectorAll('.meter').forEach((meter,i)=>{
      meter.querySelector('b').textContent=fmt.format(totals[i]);
      meter.querySelector('i').style.width=100*totals[i]/max+'%';
    });
  }
  const compare=score[$('sort').value];
  shown.sort((a,b)=>compare(b.values[active])-compare(a.values[active])||a.d.localeCompare(b.d));
  const body=$('data');
  body.replaceChildren();
  for(const r of shown){
    const v=r.values[active],cells=r.el.cells,peak=Math.max(...v,1);
    const points=[];
    r.el.querySelectorAll('circle').forEach((dot,i)=>{
      const y=27-22*v[i]/peak;
      dot.setAttribute('cy',y);
      points.push((7+40*i)+','+y);
      cells[i+2].textContent=fmt.format(v[i]);
    });
    r.el.querySelector('polyline').setAttribute('points',points.join(' '));
    [v[2]-v[1],v[2]-v[0]].forEach((change,i)=>{
      cells[i+5].textContent=signed(change);
      cells[i+5].className=tone(change);
    });
    body.appendChild(r.el);
  }
  $('empty').hidden=shown.length!==0;
  $('count').textContent='Показано '+shown.length+' из '+rows.length;
  $('sample').textContent='Измерений на траекторию · '+fmt.format(@SAMPLES@*shown.length);
  document.querySelector('.scroll').scrollTop=0;
}
paths.forEach(card=>card.addEventListener('click',()=>{active=card.dataset.path;redraw()}));
$('query').addEventListener('input',redraw);
$('observed').addEventListener('change',redraw);
$('sort').addEventListener('change',redraw);
redraw();
</script></body></html>'''


def render(report):
    rows = report['rows']
    return (PAGE.replace('@PAIRS@', str(len(rows))).replace('@OLD@', str(report['before']))
            .replace('@NEW@', str(report['after'])).replace('@SAMPLES@', str(motion.SAMPLES))
            .replace('@CARDS@', ''.join(card(p) for p in motion.PATHS))
            .replace('@ROWS@', '\n'.join(material(r) for r in rows)))


def publish(base_bundle, base_matrix, final_bundle, final_matrix, output):
    m.check(output.suffix.lower() == '.html' and not output.is_symlink() and not output.exists(),
            'Choose a new HTML output')
    report = compare(base_bundle, base_matrix, final_bundle, final_matrix)
    page = render(report)
    with output.open('x', encoding='utf-8') as out:
        out.write(page)
    return dict(pairs=len(report['rows']), seen=sum(r['seen'] for r in report['rows']),
                totals={p: [sum(r['counts'][p][i] for r in report['rows']) for i in range(3)]
                        for p in motion.PATHS})


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    for arg in ('base_bundle', 'base_matrix', 'final_bundle', 'final_matrix', 'output'):
        cli.add_argument(arg, type=Path)
    args = cli.parse_args()
    try:
        print(json.dumps(publish(**vars(args))))
    except (ValueError, KeyError, TypeError, OSError, OverflowError) as err:
        cli.error(str(err))

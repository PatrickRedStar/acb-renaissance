#!/usr/bin/env python3
"""Check both complete section sets from tests/eaves_section.c and render an offline SVG comparison."""
import argparse
import csv
import json
import math
from pathlib import Path
import statistics

ROOT = Path(__file__).resolve().parents[1]
CUTS = 100
EPS = .00001  # mm


def check(ok, reason):
    if not ok:
        raise ValueError(reason)


def trace(edges):
    # The first coordinate is the position on the unprojected strip. Ordering
    # by the displayed X instead would flatten the return under the overhang.
    points = [(0., 0., 0.)]
    for start, end in sorted(edges):
        check(start[0] < end[0] and max(abs(a - b) for a, b in zip(points[-1], start)) < EPS,
              'Broken or overlapping triangle chain')
        points.append(end)
    check(max(abs(a - b) for a, b in zip(points[-1], (1500., 1500., 0.))) < EPS, 'Unanchored strip')
    return points


def closeup(points):
    shown = []
    for _, x, z in points:
        if x > 50:
            u, v = shown[-1]
            if u < 50:
                shown.append((50., v + (50 - u) * (z - v) / (x - u)))
            break
        shown.append((x, z))
    return [[round(x, 5), round(z, 5)] for x, z in shown]


def sections(source):
    rows = csv.reader(source)
    header = next(rows, [])
    check(len(header) == 8 and header[0] == 'eaves-1' and header[1] in ('synthetic', 'HD01') and
          header[2:6] == ['100', '216', '33048', '55296'], 'Unexpected test specimen')
    projected, peak = int(header[6]), float(header[7])
    check(0 < projected <= 33048 and 0 < peak <= 16.001, 'Invalid projection summary')
    raw = [[[] for _ in range(CUTS)] for _ in range(2)]
    for mode, cut, *values in rows:
        check(mode in ('0', '1') and 0 <= int(cut) < CUTS and len(values) == 6, 'Unexpected profile')
        pt = tuple(map(float, values))
        for t, x, z in (pt[:3], pt[3:]):
            check(0 <= t <= 1500.001 and -peak-EPS <= x <= t+EPS and 0 <= z <= 35.001 and
                  t-x <= 16.001 and (mode == '1' or abs(t-x) < EPS), 'Invalid profile coordinates')
        raw[int(mode)][int(cut)].append((pt[:3], pt[3:]))

    pairs, widths = [], []
    for a, b in zip(*raw):
        before, after = trace(a), trace(b)
        check(len(before) == len(after), 'Topology changed between modes')
        for (u, _, z), (v, x, h) in zip(before, after):
            # A first-row vertex also pulls points on triangles extending
            # to the next grid row at 2 × (1500 / 9 / 16) mm.
            check(abs(u-v) < EPS and abs(z-h) < EPS and (v < 2*1500/(9*16)+EPS or abs(v-x) < EPS),
                  'Different height or displacement beyond the edge')
        width = -min(x for _, x, _ in after)
        check(math.isfinite(width) and width >= 0, 'Invalid overhang')
        pairs.append([closeup(before), closeup(after)])
        widths.append(max(0., round(width, 5)))
    positive = [i for i in range(CUTS) if widths[i] > 0]
    check(3 <= len(positive) < CUTS, 'Need both projecting and unprojected sections')
    med = statistics.median(widths[i] for i in positive)
    typical = min(positive, key=lambda i: abs(widths[i]-med))
    largest = max(positive, key=widths.__getitem__)
    flat = next(i for i, (a, b) in enumerate(pairs) if a == b)
    return dict(pairs=pairs, widths=widths, picks=[typical, largest, flat], count=len(positive),
                peak=round(peak, 5), projected=projected, synthetic=header[1] == 'synthetic')


PAGE = r'''<!doctype html>
<html lang="ru"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'">
<title>Свес черепицы · Рим 01</title>
<style>
:root{--ink:#1d3537;--teal:#126e73;--clay:#ad411d;--rule:#d8d8ce;--muted:#526364;--paper:#fffefa}
*{box-sizing:border-box}
body{margin:0;background:#f4f2eb;color:var(--ink);font:16px/1.49 system-ui,sans-serif;font-variant-numeric:tabular-nums}
main{width:min(1160px,93%);margin:0 auto;padding:24px 0 44px}
header,.switches,.top,.choice,.ends,nav{display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap}
header{border-bottom:1px solid #c5c6ba;padding:0 0 13px}
.tag,header{font-weight:650;font-size:12px;letter-spacing:.13em;text-transform:uppercase}
.id{display:flex;gap:13px;align-items:center}
h1{font:normal clamp(40px,6vw,68px)/1.07 Georgia,serif;letter-spacing:-.043em;margin:19px 0 8px}
h2{font-size:17px;line-height:1.35;margin:0}
p{margin:0} .intro{font-size:17px;max-width:910px;margin:0 0 23px;color:#40575a}
.clay{color:var(--clay)}
.panel{border:1px solid var(--rule);border-radius:16px;overflow:hidden;background:var(--paper)}
.graph{display:grid;grid-template-columns:minmax(0,1fr) 292px}
figure{margin:0;padding:19px 23px 10px}
svg{display:block}
#plot{width:100%;height:auto;overflow:visible}
#plot text{fill:var(--muted);font:17px system-ui}
#plot .area{font-size:15px;letter-spacing:.08em;font-weight:650}
#plot .warm{fill:var(--clay)}
#plot .unit{font-size:16px;font-weight:550}
button{color:var(--ink);background:var(--paper);font:600 14px/1.2 system-ui;border:1px solid var(--rule);border-radius:9px;padding:9px 13px;cursor:pointer}
button:hover{border-color:var(--teal)}
button[aria-pressed=true]{background:var(--ink);color:#fff;border-color:var(--ink)}
button:focus-visible,input:focus-visible{outline:3px solid #3c9499;outline-offset:3px}
.switches,nav{justify-content:flex-start;gap:6px}
.sample{display:inline-block;width:25px;border-bottom:3px solid #d46539;margin:0 8px 3px 0}
.before{border-bottom:3px dashed var(--teal)}
button[aria-pressed=true] .sample{border-color:#f6a17b}
button[aria-pressed=true] .before{border-color:#9fd6da}
.scale{font-size:13px;color:var(--muted)}
aside{padding:24px;background:#f1f3eb;border-left:1px solid var(--rule);display:flex;flex-direction:column;justify-content:space-between;gap:22px}
aside .tag{color:var(--muted)}
big{display:block;letter-spacing:-.055em;font:normal 64px/1.04 Georgia,serif;margin:8px 0 5px}
big small{font-size:29px;letter-spacing:0}
#explain{margin-top:11px;color:#485d5d;font-size:15px}
dl{margin:0}
dl div{padding:11px 0 0;margin-top:12px;border-top:1px solid #ced5c8}
dd{font-size:23px;margin:2px 0 0;font-weight:600}
dt{font-size:14px;color:#435959}
.cuts{border-top:1px solid var(--rule);padding:19px 25px 20px}
#bars{height:57px;width:100%;margin-top:16px;cursor:crosshair;touch-action:pan-y}
input{display:block;width:100%;margin:1px 0 2px;accent-color:var(--ink);cursor:ew-resize}
.ends{font-size:13px;color:var(--muted);gap:4px}
#position{font-size:14px;font-weight:600;color:var(--ink)}
.note{margin-top:19px;display:grid;grid-template-columns:1fr 1fr;gap:26px;color:#4c6061;font-size:14px}
.note strong{color:var(--ink)}
details{font-size:14px;color:var(--muted);margin:19px 0 0;padding-top:12px;border-top:1px solid #c5c6ba}
summary{font-weight:600;cursor:pointer;color:var(--ink)}
details p{margin:9px 0;max-width:950px}
code{font-size:13px;overflow-wrap:anywhere}
@media(max-width:900px){.graph{grid-template-columns:1fr}aside{border-left:0;border-top:1px solid var(--rule);display:grid;grid-template-columns:1fr 1fr}dl div:first-child{margin:0;border:0;padding:0}figure{padding:17px 18px 5px}}
@media(max-width:590px){main{width:96%;padding:14px 0 28px}header,.intro,h1,.note,details{margin-left:8px;margin-right:8px}header{font-size:10px;gap:6px}.intro{font-size:15px}figure{padding:12px 6px 5px}.top{gap:7px;justify-content:center}button{font-size:12px;padding:8px}.sample{width:15px;margin-right:5px}.switches,nav{gap:4px}
#plot text,#plot .area,#plot .unit{font-size:23px}
aside{padding:15px;gap:15px;display:block}big{font-size:46px}dl{display:flex;gap:13px;margin-top:16px}dl div,dl div:first-child{margin:0;border:0;padding:0;flex:1}
dt{font-size:12px}dd{font-size:18px}.cuts{padding:14px}.ends{font-size:11px}#position{font-size:12px}.note{grid-template-columns:1fr;gap:10px}}
</style></head>
<body><main>
<header><div class="id"><svg width="35" height="23" viewBox="0 0 35 23" aria-hidden="true">
<path d="M1 21H34M12 21V2" stroke="#126e73" stroke-width="1.5" stroke-dasharray="3 2"/>
<path d="M12 21L3 11L17 4L34 7" fill="none" stroke="#ad411d" stroke-width="3"/></svg>
Рим 01　/　Геометрия</div><span>Модельный профиль · CPU</span></header>
<h1>Свес черепицы</h1>
<p class="intro">__SOURCE__ Оба профиля сохраняют рельеф ряда. Меняется только вынос кромки за линию опоры. Это расчёт на тестовой сетке, вид в игре ещё предстоит проверить.</p>
<section class="panel">
<div class="graph">
<figure>
<div class="top">
<div class="switches" role="group" aria-label="Показать профили">
<button aria-pressed="true" data-mode="2">Оба</button>
<button aria-pressed="false" data-mode="0"><i class="sample before"></i>Без свеса</button>
<button aria-pressed="false" data-mode="1"><i class="sample"></i>Со свесом</button>
</div><span class="scale">Одинаковый масштаб по обеим осям</span>
</div>
<svg id="plot" role="img" aria-labelledby="graphTitle graphDesc" viewBox="0 0 800 520">
<title id="graphTitle">Профиль края в миллиметрах</title>
<desc id="graphDesc">Отрицательные значения по горизонтали означают вынос за линию опоры. Шаг мелкой сетки равен пяти миллиметрам.</desc>
<rect x="60" y="65" width="200" height="350" fill="#faeee5"/>
<rect x="260" y="65" width="500" height="350" fill="#f7f8f3"/>
<g id="grid"></g>
<path d="M260 56V415M60 415H760" fill="none" stroke="#597171" stroke-width="1.6"/>
<text class="unit" x="44" y="42" text-anchor="end">мм</text>
<text class="area warm" x="160" y="42" text-anchor="middle">ЗА КРАЕМ</text>
<text class="area" x="510" y="42" text-anchor="middle">ВВЕРХ ПО СКАТУ</text>
<text class="unit" x="410" y="508" text-anchor="middle">Вдоль ската, мм</text>
<path id="new" fill="none" stroke="#b54821" stroke-width="4.3" stroke-linejoin="round"/>
<path id="old" fill="none" stroke="#126e73" stroke-width="3.3" stroke-dasharray="9 6" stroke-linejoin="round"/>
<g id="measure">
<path id="drop" fill="none" stroke="#ad411d" stroke-dasharray="4 5" stroke-width="1.4"/>
<path id="dimension" fill="none" stroke="#ad411d" stroke-width="2"/>
<circle id="tip" r="6" fill="#fffefa" stroke="#ad411d" stroke-width="3.5"/>
</g>
<circle cx="260" cy="415" r="5.6" fill="#1d3537" stroke="#fffefa" stroke-width="2"/>
<text class="unit" x="278" y="476">Опора</text>
<path d="M260 453v17h12" fill="none" stroke="#597171"/>
</svg>
</figure>
<aside>
<div aria-live="polite">
<div class="tag" id="section"></div>
<big class="clay"><span id="amount"></span> <small>мм</small></big>
<h2 id="measureTitle">Выступ за край</h2>
<p id="explain"></p>
</div>
<dl>
<div><dt>Сечений с выступом</dt><dd id="total"></dd></div>
<div><dt>Наибольший выступ сетки</dt><dd id="peak"></dd></div>
<div><dt>Ширина тестового ската</dt><dd>3 500 мм</dd></div>
</dl>
</aside>
</div>
<div class="cuts">
<div class="choice"><h2>Положение разреза</h2>
<nav aria-label="Примеры сечений">
<button data-pick="0">Типичный выступ</button>
<button data-pick="1">Максимальный</button>
<button data-pick="2">Без выступа</button>
</nav></div>
<svg viewBox="0 0 1000 60" preserveAspectRatio="none" id="bars" aria-label="Свес на каждом из ста разрезов в новом режиме"></svg>
<input type="range" min="0" max="99" id="slider" aria-label="Номер сечения">
<div class="ends"><span>17 мм</span><output id="position" for="slider"></output><span>3 482 мм</span></div>
</div></section>
<div class="note">
<p><strong>Как читать профиль.</strong> Каждая клетка равна 5 × 5 мм. По вертикали отложена высота над плоскостью ската. Обе линии выходят из общей неподвижной точки опоры. Слева от нуля видна выступающая часть и её нижняя грань.</p>
<p><strong>Как выбраны разрезы.</strong> Столбцы показывают вынос при включённом свесе с шагом 35 мм по ширине ската. Типичный пример ближе всего к медиане среди сечений с выступом. Перемещайте ползунок, чтобы проверить любой участок.</p>
</div>
<details><summary>Что измерено и как воспроизвести сравнение</summary>
<p>Плоская заготовка 3 500 × 1 500 мм, 216 исходных треугольников. После подразделения в каждом варианте 33 048 вершин и 55 296 треугольников. Амплитуда рельефа 35 мм, вес смещения 100 %. Направление вдоль ската здесь принято за X, поперёк за −Y, нормаль за Z.</p>
<p>Сравниваются два вызова <code>swFace</code> при включённом профиле рядов и одном и том же отборе открытых рёбер <code>swRimBoundaries</code>. Меняется только <code>ACB_OVERHANG</code>. Из полученных треугольников построены ломаные по координатам после смещения всех трёх осей. Показаны первые 50 мм ската и 20 мм снаружи. Масштаб одинаковый, сглаживания формы нет.</p>
<p id="method"></p>
<p>В игре форма зависит от исходной сетки, координат материала, расстояния до камеры и отбора проходов. Здесь не оцениваются освещение, стыки соседних объектов и поведение в движении.</p>
</details>
<noscript>Для выбора сечений включите JavaScript. Страница работает без доступа к сети.</noscript>
</main>
<script>
const data=__DATA__, el=id=>document.getElementById(id);
const fmt=x=>x.toFixed(1).replace('.',','), px=x=>260+10*x, py=z=>415-10*z;
let mode=2, slice=data.picks[0];
function grid(){
 let marks='';
 for(let x=-20;x<=50;x+=5){
   marks+='<path d="M'+px(x)+' 65v350" stroke="'+(x%10?'#e7e7dd':'#d7d9ce')+'"/>';
   if(!(x%10)) marks+='<text x="'+px(x)+'" y="442" text-anchor="middle">'+(x<0?'−'+(-x):x)+'</text>';
 }
 for(let z=0;z<=35;z+=5){
   marks+='<path d="M60 '+py(z)+'h700" stroke="'+(z%10?'#e7e7dd':'#d7d9ce')+'"/>';
   marks+='<text x="44" y="'+(py(z)+6)+'" text-anchor="end">'+z+'</text>';
 }
 el('grid').innerHTML=marks;
}
function draw(){
 const [oldLine,newLine]=data.pairs[slice], d=data.widths[slice], y=17+35*slice;
 const path=pts=>pts.map(([x,z],i)=>(i?'L':'M')+px(x)+' '+py(z)).join(' ');
 el('old').setAttribute('d',path(oldLine));el('new').setAttribute('d',path(newLine));
 el('old').style.display=mode===1?'none':'';el('new').style.display=mode===0?'none':'';
 el('measure').style.display=d>0&&mode!==0?'':'none';
 const [x,z]=newLine.reduce((a,b)=>a[0]<b[0]?a:b), left=px(x), top=py(z);
 el('tip').setAttribute('cx',left);el('tip').setAttribute('cy',top);
 el('drop').setAttribute('d','M'+left+' '+top+'V415 M'+left+' 453V470');
 el('dimension').setAttribute('d','M'+left+' 464v12 M'+left+' 470H260 M260 464v12');
 el('section').textContent='Разрез '+(slice+1)+' из 100';
 el('amount').textContent=fmt(mode===0?0:d);
 el('measureTitle').textContent=mode===0?'Без выхода за край':'Выступ за край';
 el('explain').textContent=mode===0?'Рельеф ряда сохранён. Линия кромки целиком остаётся в пределах ската.':
   d>0?'Круг отмечает крайнюю точку свеса. От неё нижняя грань возвращается к опоре.':
   'На этом участке кромка остаётся в пределах ската и с включённым свесом.';
 el('position').textContent=y.toLocaleString('ru-RU')+' мм от начала края';
 el('slider').value=slice;
 el('slider').setAttribute('aria-valuetext','Разрез '+(slice+1)+', '+y+' мм');
 document.querySelectorAll('[data-mode]').forEach(b=>b.setAttribute('aria-pressed',+b.dataset.mode===mode));
 document.querySelectorAll('[data-pick]').forEach(b=>b.setAttribute('aria-pressed',data.picks[+b.dataset.pick]===slice));
 el('bars').innerHTML=data.widths.map((v,i)=>{
   const h=v*3.5,c=i===slice?'#1d3537':v?'#c86c44':'#d7d9ce';
   return '<rect x="'+(10*i+1)+'" y="'+(58-h)+'" width="8" height="'+(h+2)+'" fill="'+c+'"/>';
 }).join('')+'<path d="M'+(slice*10+5)+' 0v60" stroke="#1d3537" stroke-width="2"/>';
}
document.querySelectorAll('[data-mode]').forEach(b=>b.onclick=()=>{mode=+b.dataset.mode;draw()});
document.querySelectorAll('[data-pick]').forEach(b=>b.onclick=()=>{slice=data.picks[+b.dataset.pick];mode=2;draw()});
el('slider').oninput=e=>{slice=+e.target.value;draw()};
el('bars').onclick=e=>{
 const r=el('bars').getBoundingClientRect();
 slice=Math.min(99,Math.max(0,Math.floor(100*(e.clientX-r.left)/r.width)));draw();
};
el('total').textContent=data.count+' из 100';
el('peak').textContent=fmt(data.peak)+' мм';
el('method').textContent='Счётчик свеса отметил '+data.projected+' вершин. Вынос измеряется от самой границы, а не от начального положения вершины. Максимум на всей сетке '+fmt(data.peak)+' мм. Максимум среди 100 разрезов '+fmt(Math.max(...data.widths))+' мм.';
grid();draw();
</script></body></html>'''


def render(data):
    source = ('Использована синтетическая карта высот.' if data['synthetic'] else
              'Использована локальная карта высот черепицы, уровень 256 × 256.')
    return PAGE.replace('__SOURCE__', source).replace('__DATA__', json.dumps(data, separators=(',', ':'), allow_nan=False))


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('source', type=Path)
    cli.add_argument('out', nargs='?', type=Path, help='Omit for verification only')
    args = cli.parse_args()
    with args.source.open('r', encoding='ascii', newline='') as f:
        data = sections(f)
    if args.out:
        if args.out.resolve().is_relative_to(ROOT):
            cli.error('Keep local profiles outside the repository')
        with args.out.open('x', encoding='utf-8') as f:
            f.write(render(data))
    print(f"PASS {data['count']}/{CUTS} projecting, mesh peak {data['peak']:.4f} mm")

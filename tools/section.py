"""Convert sections from tests/courses.c into an offline lab chart."""
import argparse
import csv
import json
from pathlib import Path
import math
BASE=Path(__file__).resolve().parents[1]
def sections(source):
    raw=[[[] for _ in range(9)] for _ in range(2)]
    for m,s,x,y,u,v in csv.reader(source):
        if m not in ('0','1') or s not in '012345678' or len(s)!=1:
            raise ValueError('Unexpected variant or strip')
        a,b=sorted(((float(x),float(y)),(float(u),float(v))))
        for p,q in (a,b):
            if not (math.isfinite(p) and math.isfinite(q) and 0<=p<=250.001 and 0<=q<=35.001):
                raise ValueError('Invalid coordinates')
        raw[int(m)][int(s)].append((a,b))
    for group in raw:
        for i,edges in enumerate(group):
            edges.sort()
            if not edges: raise ValueError('Missing cross-section')
            pts=[(0.,0.)]
            for a,b in edges:
                if max(abs(x-y) for x,y in zip(pts[-1],a))>.0001:raise ValueError('Discontinuous cross-section')
                pts.append(b)
            if abs(pts[-1][0]-250.)>.0001 or abs(pts[-1][1])>.0001:raise ValueError('Open boundary')
            group[i]=[[round(x,4),round(y,4)] for x,y in pts]
    return raw

PAGE='''<!doctype html><html lang="ru"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Кромка черепицы · Рим</title>
<style>
*{box-sizing:border-box}body{background:#151715;color:#ece9df;max-width:1280px;padding:5vw;margin:0 auto;font:17px/1.53 system-ui}
small{color:#eaba85;letter-spacing:.13em}h1{font:normal clamp(38px,6vw,78px)/1.08 Georgia;margin:.25em 0;letter-spacing:-.04em}
p{max-width:880px}svg{display:block;width:100%;margin:1em 0;overflow:visible}
mark{background:none;color:#f4b184}main{border-block:1px solid #49504c;margin:1.75em 0;padding:1.5em 0}
label{color:#c3cbc6}input{accent-color:#eaba85;cursor:pointer}input[type=range]{width:100%;margin:.8em 0}
.controls{display:flex;flex-wrap:wrap;gap:1em 2em}output{color:#eee;font-variant-numeric:tabular-nums}strong{font-weight:550}
#legend{color:#b4d7d0}footer{font-size:.92em;color:#b8c2bc}
@media (max-width:680px){svg text{font-size:23px}body{font-size:16px}}
</style></head>
<body><small>BROTHERHOOD　/　ROME 01　/　ПРОВЕРКА НА CPU</small>
<h1>Профиль черепицы</h1>
<p>Что происходит с кромкой, если разрезать тестовый скат вдоль ряда? <mark>Золотая линия</mark> показывает новую форму с загнутым краем. <span id="legend">Пунктир</span> показывает обычное смещение вершин по высоте. Исходная геометрия теста лежит на нулевой отметке.</p>
<main><div class="controls"><label><input id="before" type="checkbox" checked> Обычный рельеф</label>
<label><input id="after" type="checkbox" checked> Профиль ряда</label>
<label><input id="zoom" type="checkbox"> Первые 25 мм</label></div>
<svg id="plot" role="img" aria-label="Геометрия сечения тестового ската в миллиметрах" viewBox="0 0 1060 310">
<defs><clipPath id="window"><rect x="60" width="960" height="254"/></clipPath></defs>
<g fill="#c6cec9" font-size="17"><text x="0" y="46">35</text><text x="0" y="136">20</text><text x="0" y="256">0</text>
<text x="60" y="290">0 мм</text><text id="middle" x="540" y="290" text-anchor="middle"></text><text id="end" x="1020" y="290" text-anchor="end"></text></g>
<path d="M60 40H1020M60 130H1020M60 250H1020M540 40V250" stroke="#52564f" stroke-dasharray="4 5"/>
<g clip-path="url(#window)">
<path id="fill" fill="#eaba851f"/><path id="line0" fill="none" stroke="#94c6b5" stroke-dasharray="6 4" stroke-width="2.8"/>
<path id="line1" fill="none" stroke="#efb174" stroke-width="3.1"/></g></svg>
<label for="cut">Сместить разрез поперёк ската</label>
<input type="range" min="0" max="8" value="5" id="cut">
<output id="label" aria-live="polite"></output>
</main>
<footer><p>Девять сечений через треугольники, которые построил мод. Размер плоской заготовки 1000 × 250 мм задан в тесте. Значения высоты рассчитаны с локальной картой материала. Оси по вертикали и горизонтали имеют разный масштаб.</p>
<p>Тест позволяет проверить, остаётся ли закреплённой внешняя граница, где начинается подъём и как сохраняются просветы. Вид в игре зависит также от реальной сетки, угла камеры, освещения и сглаживания. Эти данные не подтверждают срабатывание эффекта в игре.</p></footer>
<script>
const data=DATA;
function get(id){return document.getElementById(id)}
function draw(){
 const max=get('zoom').checked?25:250,n=Number(get('cut').value);
 get('middle').textContent=String(max/2).replace('.',',')+' мм';
 get('end').textContent=max+' мм';
 for(let i=0;i<2;i++){
  const d=data[i][n].map(([x,y],j)=>(j?'L':'M')+(60+x/max*960)+' '+(250-y*6)).join(' ');
  get('line'+i).setAttribute('d',d);
  get('line'+i).style.display=get(i?'after':'before').checked?'':'none';
  if(i){get('fill').setAttribute('d',d+' Z');get('fill').style.display=get('line1').style.display}
 }
 const tops=data.map(group=>Math.max(...group[n].filter(p=>p[0]<=max).map(p=>p[1])).toFixed(1).replace('.',','));
 get('label').textContent='Разрез '+(n+1)+' из 9　·　'+(71+n*103)+' мм от края　·　Максимум в выбранных точках　'+tops[0]+' → '+tops[1]+' мм';
}
document.querySelectorAll('input').forEach(x=>x.oninput=draw);
draw();
</script></body></html>'''
if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('source',type=Path)
    cli.add_argument('out',type=Path)
    args=cli.parse_args()
    if args.out.resolve().is_relative_to(BASE):cli.error('Keep local asset measurements outside Git')
    with args.source.open('r',encoding='ascii') as f:pts=sections(f)
    with args.out.open('x',encoding='utf-8') as f:f.write(PAGE.replace('DATA',json.dumps(pts,separators=(',',':'))))

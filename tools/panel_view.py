#!/usr/bin/env python3
"""Compare --sections from the same verified profiles fixture with steps off and on."""
import argparse
import csv
import json
import math
from pathlib import Path
import re

DOORS=('f1349b86','0567e7f1')

def load(path):
    data={}
    with path.open(encoding='ascii',newline='') as f:
        for cells in csv.reader(f,strict=True):
            if len(cells)!=5+513*3 or not re.fullmatch('[a-f0-9]{8}',cells[0]):
                raise ValueError('Invalid section')
            key,idx=cells[0],int(cells[1])
            row=list(map(float,cells[2:]))
            if (key,idx) in data or idx not in range(3) or not all(math.isfinite(x) for x in row):
                raise ValueError('Duplicate or malformed samples')
            data[key,idx]=row
    return data

def compare(flat,steps):
    expected={(k,i) for k in DOORS for i in range(3)}
    if flat.keys()!=steps.keys() or {k for k in flat if flat[k]!=steps[k]}!=expected:
        raise ValueError('Changed sections do not match panel selections')
    curves=[]
    for key in DOORS:
        for idx in range(3):
            a,b=(d[key,idx] for d in (flat,steps))
            curves.append([a[3::3],b[3::3]])
            if a[:3]!=b[:3] or not 0<a[0]<=18 or not all(0<=h<=a[0]+.01 for c in curves[-1] for h in c):
                raise ValueError('Invalid displacement')
    return curves

PAGE="""<!doctype html><html lang="ru"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Rome · Профиль филёнки</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#101918;color:#f8eed7;font:17px/1.53 system-ui,sans-serif}
main{width:min(95%,1080px);margin:4vh auto 0;padding:16px}header,.row{display:flex;justify-content:space-between;align-items:center;gap:12px;flex-wrap:wrap}
header{color:#8ed5c2;border-bottom:1px solid #48524c;padding-bottom:15px;letter-spacing:2px;font-size:12px}
h1{font:normal clamp(34px,6vw,65px)/1.07 Georgia,serif;margin:35px 0 15px}p{color:#bfcbc5;max-width:79ch}
a{color:inherit}select,button{background:#1a2c2a;color:inherit;padding:9px 14px;border:1px solid #536963;border-radius:4px;font:inherit}
button{cursor:pointer}button:hover,select:hover{border-color:#90e2ce}svg{display:block;width:100%;margin-top:24px;touch-action:pan-y}
section{margin-top:30px;border:1px solid #364b45;padding:20px 24px;border-radius:8px;background:#152220}
.early{color:#f3be7d}.late{color:#92ead0}output{font-variant-numeric:tabular-nums}input{width:100%;accent-color:#92ead0;margin:6px 0 20px}
footer{color:#a7b5b1;font-size:14px;padding:20px 0 30px}small{color:#a7b5b1}b{font-weight:550}
@media(max-width:620px){main{padding:5px}section{padding:12px}.row{font-size:15px}select,button{padding:8px}svg{margin-top:8px}}
</style>
<main><header><span>ROME 01 &nbsp; / &nbsp; ГЕОМЕТРИЯ</span><a href="materials.html">МАТЕРИАЛЫ ↗</a></header>
<h1>Срез дверной филёнки</h1>
<p>Две скруглённые кромки разделены узкой полкой. На графике можно увидеть, где эта полка выступает сильнее и где уходит вглубь. Выберите дверь и проведите по сечению.</p>
<div class="row"><select id="door" aria-label="Дверь"><option>Дверь 01 · f1349b86</option><option>Дверь 02 · 0567e7f1</option></select>
<select id="line" aria-label="Сечение"><option>Верхнее сечение</option><option>Центральное сечение</option><option>Нижнее сечение</option></select>
<button id="peak">К наибольшему сдвигу</button></div>
<section><div class="row"><span class="early">┄ Прежняя форма</span><span class="late">━ Две фаски</span><small>Высота рельефа, мм</small></div>
<svg id="plot" role="img" aria-label="Высота поверхности до и после изменения" viewBox="0 0 960 306">
<g stroke="#3a4e47"><path d="M48 20H948M48 108H948M48 196H948M48 284H948"/></g>
<g fill="#b0c2ba" font-family="system-ui" font-size="18"><text x="4" y="26">18</text><text x="4" y="114">12</text><text x="4" y="202">6</text><text x="4" y="290">0</text></g>
<path id="old" stroke="#f3be7d" stroke-width="2.6" stroke-dasharray="6 4" fill="none"/>
<path id="now" stroke="#92ead0" stroke-width="2.4" fill="none"/>
<path id="cursor" stroke="#f8eed7" opacity=".8"/><circle id="a" r="5" fill="#f3be7d"/><circle id="b" r="5" fill="#92ead0"/></svg>
<input type="range" min="0" max="512" id="pos" aria-label="Точка сечения">
<div class="row"><output class="early" id="av"></output><output class="late" id="bv"></output><output id="delta"></output></div></section>
<footer>В каждом сечении 513 отсчётов по треугольникам тестовой сетки. Расчёт с картами высоты владельца, при полном рельефе. Вертикальный масштаб увеличен. По этим данным нельзя оценить вид двери в городе или частоту кадров.</footer></main>
<script>
const data=__CURVES__, el=k=>document.getElementById(k), X=i=>48+900*i/512, Y=h=>284-264*h/18;
const mm=x=>x.toFixed(2).replace('.',',')+' мм', set=(k,n,v)=>el(k).setAttribute(n,v);
let curves;
function move(){
 const i=+el('pos').value, h=curves[0][i], j=curves[1][i], diff=j-h;
 set('cursor','d','M'+X(i)+' 12V292');
 for(const [k,v] of [['a',h],['b',j]]){set(k,'cx',X(i));set(k,'cy',Y(v))}
 el('av').textContent='Было '+mm(h);el('bv').textContent='Стало '+mm(j);
 el('delta').textContent='Сдвиг '+(diff>0?'+':'')+mm(diff);
}
function redraw(){
 curves=data[el('door').selectedIndex*3+el('line').selectedIndex];
 curves.forEach((list,k)=>set(k?'now':'old','d','M'+list.map((h,i)=>X(i)+','+Y(h)).join('L')));
 const diff=curves[0].map((v,i)=>Math.abs(v-curves[1][i]));
 el('pos').value=diff.indexOf(Math.max(...diff));move();
}
el('door').onchange=el('line').onchange=el('peak').onclick=redraw;
el('pos').oninput=move;
el('plot').onpointerdown=el('plot').onpointermove=e=>{
 if(e.pointerType==='touch'&&!e.buttons)return;
 const x=(e.clientX-el('plot').getBoundingClientRect().left)/el('plot').getBoundingClientRect().width;
 el('pos').value=Math.min(512,Math.max(0,Math.round((960*x-48)*512/900)));move();
};redraw();
</script></html>"""

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('baseline','candidate','out'):
        parser.add_argument(name,type=Path)
    args=parser.parse_args()
    curves=compare(load(args.baseline),load(args.candidate))
    with args.out.open('x',encoding='utf-8') as file:
        file.write(PAGE.replace('__CURVES__',json.dumps(curves,separators=(',',':'),allow_nan=False)))

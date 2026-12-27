"""Generate a local-only, self-contained diagram from tests/profiles.c --sections."""
import argparse
import csv
import json
import math
from pathlib import Path

NAMES = {
    'fc1f7b74':'Черепица', '0ee03349':'Старая кладка', '8cf6cf8c':'Каменный цоколь',
    '4ca101b6':'Расколотый мрамор', 'a9ad9535':'Детали крыши', 'f1349b86':'Дверь 01',
    '9f798707':'Профиль 02', '8e294ee9':'Профиль 01', '0567e7f1':'Дверь 02',
    'b1ac1478':'Орнамент', '3d35fdda':'Карниз замка', '56fe7441':'Деревянная дверь',
    '8737c7d1':'Дверь R'
}

def parse(rows):
    data = {k: [None]*3 for k in NAMES}
    for row in rows:
        if len(row) != 5+513*3 or row[0] not in NAMES or row[1] not in ('0','1','2'):
            raise ValueError('Bad section header')
        slots,i=data[row[0]],int(row[1])
        values=list(map(float,row[2:]))
        h,outer,ramp=values[:3]
        if (slots[i] is not None or not all(map(math.isfinite,values)) or
                not 0<h<=35 or not 0<ramp<=outer<=13 or
                any(not 0<=v<=h+.01 if j%3==0 else abs(v)>127 for j,v in enumerate(values[3:]))):
            raise ValueError('Invalid or duplicate section')
        slots[i]=values
    if any(None in slots or len({tuple(x[:3]) for x in slots})!=1 for slots in data.values()):
        raise ValueError('Missing or inconsistent sections')
    return data

HTML="""<!doctype html><html lang="ru"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Рим · Рельеф и свет</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#191c1e;color:#f5eee1;font:16px/1.53 system-ui}
main{width:min(1040px,93%);margin:5vh auto}header{font-weight:bold;letter-spacing:.18em;color:#e4b782;font-size:12px}
h1{font:normal clamp(38px,6vw,67px)/1.08 Georgia;margin:17px 0}
p,small{color:#c4c6bf;max-width:79ch}label{min-width:0;font-size:14px}
section{display:grid;grid-template-columns:repeat(auto-fit,minmax(182px,1fr));gap:22px;border-block:1px solid #494b49;padding:22px 0;margin:29px 0}
input,select{width:100%;margin:7px 0 0;accent-color:#e2af77;background:#262b2c;color:#fff;font:inherit}
input{height:32px;cursor:pointer}select{border:1px solid #697070;padding:9px;border-radius:4px}
output,b{color:#ffd7a6;font-variant-numeric:tabular-nums}output{float:right}canvas{width:100%;height:280px;display:block;margin:10px 0 18px;cursor:crosshair}
.legend{display:flex;flex-wrap:wrap;gap:6px 26px;color:#c4c6bf;font-size:14px}
b{font-weight:500}#key{color:#8ed2c7}#read{min-height:1.75em;font-variant-numeric:tabular-nums}
footer{padding-top:18px;border-top:1px solid #414548;margin:20px 0}
a{color:#e4b782}summary{cursor:pointer;color:#9ad5cc}
</style><main><header>ROME 01 &nbsp; / &nbsp; МАТЕРИАЛЫ</header>
<h1>Как рельеф ловит свет</h1>
<p>Смести свет влево и вправо. Проследи, как меняются блики на выступах и как поверхность выравнивается вдали. Это разрез тестовой сетки шириной 3,5 м. Игровую сцену здесь не моделируем.</p>
<section>
<label>Материал<select id="mat"></select></label>
<label>Сечение<select id="line"><option value="0">Верхнее</option><option value="1">Среднее</option><option value="2">Нижнее</option></select></label>
<label>Угол света <output id="phi"></output><input type="range" min="-85" max="85" value="-73" id="angle"></label>
<label>Дистанция <output id="range"></output><input type="range" min="0" max="14" step=".1" value="2" id="dist"></label>
</section>
<div class="legend"><span>Верхняя полоса · плоскость</span><span>Нижняя · <b>с учётом наклона</b></span><span id="key"></span></div>
<canvas id="chart" role="img" aria-label="Свет и высота профиля в миллиметрах"></canvas>
<div class="legend"><span>Пик сечения &nbsp;<b id="peak"></b></span><span>Высота по дистанции &nbsp;<b id="gain"></b></span><span>Затухание &nbsp;<b id="fade"></b></span></div>
<p id="read"></p>
<footer><details><summary>Как читать диаграмму</summary>
<p>На сетке 3,5 × 1,5 м взяты 513 пересечений треугольников вдоль каждой линии. Высота увеличена по вертикали. У каждого материала своя шкала. Высота и наклон вычислены кодом модуля для локальной карты высот. Полная детализация предполагает, что подготовка уже закончилась.</p>
<p>Освещённость показана условно. Использован один направленный источник, рассеянный свет и постоянный цвет. Эффекты карты нормалей, заслонение, тени и цветокоррекция игры сюда не входят. Отрицательный угол направляет свет слева, ноль соответствует освещению по нормали.</p>
</details></footer></main>
<script>
'use strict';
const names=@@NAMES@@,data=@@DATA@@;
const el=id=>document.getElementById(id),canvas=el('chart'),ctx=canvas.getContext('2d');
const num=(x,d=1)=>x.toFixed(d).replace('.',',');
for(const [key,name] of Object.entries(names))el('mat').add(new Option(name,key));
el('mat').value='8737c7d1';
let pos=256;
function draw(){
 const key=el('mat').value,row=data[key][+el('line').value], [h,outer,ramp]=row;
 const d=+el('dist').value,deg=+el('angle').value,rad=deg*Math.PI/180;
 const t=Math.max(0,Math.min(1,(outer-d)/ramp)),w=t*t*(3-2*t);
 const W=canvas.clientWidth,H=280,ratio=Math.min(2,window.devicePixelRatio||1);
 canvas.width=W*ratio;canvas.height=H*ratio;ctx.scale(ratio,ratio);
 const X=i=>46+(W-58)*i/512,Y=v=>245-146*v/h;
 const base=Math.cos(rad),side=Math.sin(rad);
 function lum(i){
   const x=row[4+3*i]*.2*w/127,y=row[5+3*i]*.2*w/127;
   return .16+.84*Math.max(0,(base+x*side)/Math.sqrt(1+x*x+y*y));
 }
 const tint=v=>'rgb('+[255,216,168].map(x=>Math.round(x*Math.pow(v,.65))).join(',')+')';
 const val=i=>w*row[3+3*i];
 ctx.fillStyle=tint(.16+.84*base);ctx.fillRect(46,8,W-58,28);
 for(let i=0;i<512;i++){ctx.fillStyle=tint(lum(i));ctx.fillRect(X(i),39,X(i+1)-X(i)+.9,33)}
 ctx.font='12px system-ui';ctx.fillStyle='#b9c3c0';ctx.textAlign='right';
 for(const z of [0,.5,1]){
    ctx.fillText(num(z*h,z*h%1?1:0),38,Y(z*h)+4);
    ctx.fillRect(46,Y(z*h),W-58,.45);
 }
 ctx.fillText('мм',38,82);
 ctx.textAlign='center';ctx.fillText('1,75 м',X(256),268);
 ctx.textAlign='left';ctx.fillText('0 м',46,268);ctx.textAlign='right';ctx.fillText('3,50 м',X(512),268);
 ctx.beginPath();ctx.moveTo(X(0),245);
 for(let i=0;i<=512;i++)ctx.lineTo(X(i),Y(val(i)));
 ctx.lineTo(X(512),245);ctx.fillStyle='#294842';ctx.fill();ctx.strokeStyle='#8ed2c7';ctx.lineWidth=1.6;ctx.stroke();
 ctx.fillStyle='#f8c68a';ctx.fillRect(X(pos),5,1,242);ctx.beginPath();ctx.arc(X(pos),Y(val(pos)),4,0,Math.PI*2);ctx.fill();
 el('phi').textContent=deg+'°';el('range').textContent=num(d)+' м';el('key').textContent=key;
 el('gain').textContent=Math.round(w*100)+'%';el('fade').textContent=(outer-ramp)+'–'+outer+' м';
 el('peak').textContent=num(Math.max(...Array.from({length:513},(_,i)=>val(i))))+' мм';
 el('read').textContent='На отметке '+num(pos*3.5/512,2)+' м высота '+num(val(pos))+' мм, яркость '+Math.round(100*lum(pos))+'% (плоскость '+Math.round(16+84*base)+'%).';
}
canvas.addEventListener('pointermove',e=>{pos=Math.max(0,Math.min(512,Math.round((e.offsetX-46)*512/(canvas.clientWidth-58))));draw()});
for(const k of ['mat','dist','angle','line'])el(k).addEventListener('input',draw);
window.addEventListener('resize',draw);draw();
</script></html>
"""

if __name__ == '__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('csv',type=Path)
    cli.add_argument('output',type=Path)
    a=cli.parse_args()
    if a.output.resolve().is_relative_to(Path(__file__).resolve().parents[1]):
        cli.error('Choose an output outside Git')
    with a.csv.open(newline='') as f:
        data=parse(csv.reader(f))
    with a.output.open('x',encoding='utf-8') as out:
        out.write(HTML.replace('@@DATA@@',json.dumps(data,separators=(',',':'))).replace('@@NAMES@@',json.dumps(NAMES)))

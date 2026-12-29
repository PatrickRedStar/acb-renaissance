"""Package unmodified GPU readbacks with their matching local material hashes."""
import argparse
import base64
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT=Path(__file__).resolve().parents[1]
KINDS={'contour':'Двери и карнизы','stone':'Камень','ground':'Покрытия','masonry':'Кладка','marble':'Мрамор','wood':'Дерево',
       'metal':'Металл','tile':'Черепица','plaster':'Штукатурка','profile':'Профили'}
LABELS={'f1349b86':'Дверь 01','0567e7f1':'Дверь 02','b1ac1478':'Резной карниз','f85e39d8':'Покрытие земли',
    'fc1f7b74':'Черепица','0ee03349':'Старая кладка','4ca101b6':'Расколотый мрамор',
    '56fe7441':'Деревянная дверь','570fea68':'Светлая штукатурка','723be0a5':'Кирпич',
    '55b92664':'Мостовая','3d35fdda':'Карниз замка','8737c7d1':'Дверь R',
    'a81d52d0':'Песчаный грунт','d2cd55d6':'Кровельный металл','8cf6cf8c':'Каменный цоколь',
    '97e85d8b':'Рельефный камень','a9ad9535':'Детали крыши','0854c490':'Профиль 03',
    '2b8ea71f':'Мрамор','3c8bcb93':'Кирпичная отделка','5b2e7704':'Каменный пол',
    '5df42f6c':'Фронтон','8e294ee9':'Профиль фасада 01','9f798707':'Профиль фасада 02',
    'a3eb31cc':'Дверной орнамент','c28cbda0':'Профиль 02','efe8183c':'Металлический орнамент',
    'f3b755f5':'Лепнина','feb0bc74':'Металлический декор',
    '125d7a5d':'Деревянная створка','3fc484d8':'Мелкая мраморная плитка',
    '6f72f242':'Древесина','75c719f7':'Камень с галькой','79763125':'Металлическая пластина',
    '7ed061f2':'Каменная плитка пола','c846351c':'Металлическая отделка','f93aa86f':'Кирпичная стена',
}


def frames(labs,pack,assets=None):
    manifest=json.loads((pack/'pack.json').read_text())['files']
    data=[]
    entries={r['diffuse']:r for r in json.loads((pack/'materials.json').read_text())['pairs']}
    known=set()
    for folder in labs:
        info=json.loads((folder/'inputs.json').read_text())
        if hashlib.sha256((folder/'pack.exe').read_bytes()).hexdigest()!=info['exe_sha256']:
            raise ValueError('Different binary')
        samples=[json.loads(line) for line in (folder/'pack-results.jsonl').read_text().splitlines()]
        for case,row in zip(info['cases'],samples,strict=True):
            for role in ['diffuse','normal']:
                key=row[role]
                if not re.fullmatch('[a-f0-9]{8}',key) or case[role]['key']!=key:
                    raise ValueError('Mismatched pair')
                ref=manifest[key+'.tex']
                if case[role]['original_sha256']!=ref['source'] or case[role]['overlay_sha256']!=ref['result']:
                    raise ValueError('Different texture data')
            key=row['diffuse']
            if (key in known or row['pixels']!=512*512 or any(row[k]!=0 for k in
                    ('alpha_changed','far_changed','repeat_changed')) or not 0<row['lit_changed']<=row['pixels']):
                raise ValueError('Duplicate or invalid measurements')
            known.add(key)
            ppm=(folder/('pair-'+key+'.ppm')).read_bytes()
            if not ppm.startswith(b'P6\n1024 512\n255\n') or len(ppm)!=16+1024*512*3:
                raise ValueError('Unexpected frame format')
            png=subprocess.run(['pnmtopng'],input=ppm,capture_output=True,check=True).stdout
            r=entries[key]
            if r['normal']!=row['normal']:
                raise ValueError('Different normal')
            if assets:
                with (assets/(key+'.png')).open('xb') as f:f.write(png)
                src=assets.name+'/'+key+'.png'
            else:
                src='data:image/png;base64,'+base64.b64encode(png).decode('ascii')
            d,n=case['diffuse'],case['normal']
            category=KINDS[r['kind']]
            data.append(dict(key=key,title=LABELS.get(key,category+' · '+key),category=category,
                             observed=bool(r['frames']),mae=row['lit_rgb_mae'],src=src,
                             changed=row['lit_changed'],tail=row['tail_mip'],
                             grid=' / '.join(str(m['width'])+' × '+str(m['height']) for m in (d,n)),
                             crop=min(512,max(d['width'],n['width']),max(d['height'],n['height']))))
    data.sort(key=lambda r:(not r['observed'],list(LABELS).index(r['key']) if r['key'] in LABELS else 99,
                            r['category'],-r['mae']))
    if not data:raise ValueError('No frames')
    return data


PAGE="""<!doctype html><html lang="ru"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Рим · Сравнение материалов</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#181b1c;color:#f8f2e7;font:16px/1.53 system-ui}
main{width:min(1040px,93%);margin:5vh auto 7vh}header{font-weight:bold;letter-spacing:.18em;color:#e4b782;font-size:12px}
h1{font:normal clamp(38px,5.4vw,63px)/1.1 Georgia;margin:17px 0}
p,small{color:#c6c8c0;max-width:78ch}section{display:grid;grid-template-columns:512px 1fr;gap:40px;margin-top:27px}
aside{min-width:0}figure{position:relative;margin:0;max-width:512px;aspect-ratio:1;overflow:hidden;background:#262829;touch-action:pan-y;cursor:ew-resize}
img{position:absolute;width:200%;height:100%;user-select:none;pointer-events:none;top:0}
#old{left:0}#new{left:-100%}#cut{position:absolute;width:1px;height:100%;background:#ffdfb6;top:0}
strong{position:absolute;top:14px;padding:4px 10px;background:#141616da;font-size:13px;font-weight:500;pointer-events:none}
#l{left:12px}#r{right:12px;color:#ffdaa4}nav{display:flex;gap:10px;margin-bottom:12px}
button,select{background:#262a2b;border:1px solid #6c7472;border-radius:4px;color:#fff;padding:10px 12px;font:inherit;cursor:pointer}
select{flex:1;min-width:0}button:hover,select:hover{border-color:#e4b782}input{width:100%;margin:16px 0;accent-color:#e4b782}
button[aria-pressed=true]{color:#ffdaa4;border-color:#e4b782;background:#38332c}
dl{margin:23px 0 16px}dl div{display:flex;justify-content:space-between;border-top:1px solid #394140;padding:8px 0;gap:16px}
dt{color:#c7c9c4}dd{color:#a7d9cf;font-variant-numeric:tabular-nums;margin:0}small{display:block;font-size:14px}
a{color:#e4b782}@media(max-width:910px){section{display:flex;flex-direction:column;gap:16px}figure{width:100%;margin:auto}aside{width:min(512px,100%);margin:auto}main{margin-top:22px}}
</style><main><header>ROME 01 &nbsp; / &nbsp; СТЕНД D3D9</header>
<h1>Материалы под боковым светом</h1>
<p>Двигай разделитель прямо по поверхности или переключай «До» и «После». Здесь реальные результаты отрисовки двух комплектов на одной тестовой плоскости. В игре ракурс, тени и освещение будут другими.</p>
<section><figure id="stage"><img id="old" alt="Исходный материал"><img id="new" alt="Новый материал"><div id="cut"></div>
<strong id="l">До · y9</strong><strong id="r">После · Rome 01</strong></figure>
<aside><nav><select id="group" aria-label="Группа материалов"></select>
<select id="order" aria-label="Сортировка"><option value="default">По порядку</option><option value="max">Сильнее</option><option value="min">Слабее</option></select></nav>
<nav><button id="prev" aria-label="Назад">←</button><select id="mat" aria-label="Материал"></select><button id="next" aria-label="Вперёд">→</button></nav>
<small><a id="keylink" title="Ссылка на этот материал"><span id="pos"></span></a></small><input type="range" min="0" max="100" value="50" id="slider" aria-label="Положение разделителя">
<nav><button id="base">До</button><button id="mid">Сравнить</button><button id="trial">После</button></nav>
<dl><div><dt>Цвет / нормали</dt><dd id="grid"></dd></div><div><dt>Изменилось пикселей</dt><dd id="pixels"></dd></div>
<div><dt>Средняя разница RGB</dt><dd id="mae"></dd></div>
<div><dt>Дальний план</dt><dd id="far"></dd></div>
<div><dt>Повторный кадр</dt><dd>совпал</dd></div></dl>
<small><span id="crop"></span> Одинаковые координаты и боковой свет. Разница рассчитана по каналам RGB в шкале 0–255. Она показывает силу изменения. Качество оценивай по рисунку поверхности, читаемости швов и характеру бликов.</small>
</aside></section></main>
<script>
'use strict';
const data=@@FRAMES@@,el=id=>document.getElementById(id);
let list=data;
const groups=['Встречались в кадрах','Все материалы',...new Set(data.map(p=>p.category))];
const subset=g=>data.filter(p=>g===1||(g===0?p.observed:p.category===groups[g]));
groups.forEach((g,i)=>{const n=subset(i).length;if(n)el('group').add(new Option(g+' · '+n,String(i)))});
function update(){
  const item=list[+el('mat').value],g=+el('group').value;
  list=subset(g);
  if(el('order').value!=='default'){
    const sign=el('order').value==='min'?1:-1;list.sort((a,b)=>sign*(a.mae-b.mae));
  }
  el('mat').replaceChildren();
  list.forEach((p,i)=>el('mat').add(new Option(p.title,String(i))));
  select(Math.max(0,list.indexOf(item)));
}
function split(x){
  const v=Math.max(0,Math.min(100,x));
  el('slider').value=v;el('new').style.clipPath='inset(0 0 0 '+(50+v/2)+'%)';
  el('cut').style.left=v+'%';el('cut').hidden=v===0||v===100;
  el('l').hidden=v<30;el('r').hidden=v>65;
  for(const [button,n] of [['base',100],['mid',50],['trial',0]])el(button).setAttribute('aria-pressed',String(n===v));
}
function select(n){
  const i=(n+list.length)%list.length,p=list[i];
  el('mat').value=String(i);
  el('keylink').href='#'+p.key;
  el('old').src=el('new').src=p.src;
  el('pos').textContent=(i+1)+' из '+list.length+'  ·  '+p.key+(p.observed?'  ·  есть в журнале':'  ·  из каталога');
  el('grid').textContent=p.grid;
  el('crop').textContent='Центр более плотной карты, '+p.crop+' × '+p.crop+' текселей'+(p.crop===128?', увеличение 4×.':'.');
  el('pixels').textContent=(p.changed/262144*100).toFixed(1).replace('.',',')+' %';
  el('mae').textContent=p.mae.toFixed(2).replace('.',',')+' / 255';
  el('far').textContent='совпал на mip '+p.tail;
}
const drag=e=>{const r=el('stage').getBoundingClientRect();split((e.clientX-r.left)*100/r.width)};
el('stage').onpointerdown=e=>{el('stage').setPointerCapture(e.pointerId);drag(e)};
el('stage').onpointermove=e=>{if(e.buttons===1)drag(e)};
el('mat').onchange=e=>select(+e.target.value);
el('prev').onclick=()=>select(+el('mat').value-1);el('next').onclick=()=>select(+el('mat').value+1);
el('base').onclick=()=>split(100);el('mid').onclick=()=>split(50);el('trial').onclick=()=>split(0);
el('slider').oninput=e=>split(+e.target.value);
el('group').onchange=el('order').onchange=update;
function jump(){
  const target=data.find(p=>'#'+p.key===window.location.hash.toLowerCase());
  if(!target){update();return}
  el('group').value=target.observed?'0':'1';update();
  select(list.indexOf(target));
}
window.addEventListener('hashchange',jump);jump();split(50);
</script></html>
"""

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('bundle',type=Path)
    cli.add_argument('out',type=Path)
    cli.add_argument('labs',type=Path,nargs='+')
    cli.add_argument('--linked',action='store_true',help='Use a sibling folder for large galleries')
    a=cli.parse_args()
    if any(a.out.resolve().is_relative_to(p.resolve()) for p in (ROOT,a.bundle,*a.labs)):
        cli.error('Choose an output outside Git and inputs')
    if a.out.exists() or a.out.is_symlink():cli.error('Choose an unused path')
    assets=None
    if a.linked:
        if not re.fullmatch('[a-zA-Z0-9_-]+',a.out.stem):cli.error('Use a simple filename')
        assets=a.out.with_name(a.out.stem+'-images')
        assets.mkdir()
    doc=frames(a.labs,a.bundle,assets)
    with a.out.open('x',encoding='utf-8') as f:f.write(PAGE.replace('@@FRAMES@@',json.dumps(doc)))
    print('Packed',len(doc),'local material comparisons')

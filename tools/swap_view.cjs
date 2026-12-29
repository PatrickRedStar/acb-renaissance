/* Plot readback samples from the D3D9 light fixture. No game files needed. */
'use strict';
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const [root, metrics, output] = process.argv.slice(2);
if (!metrics || !output) throw Error('node tools/swap_view.cjs <lab> <new-summary.json> <new-report.html>');
const log = fs.readFileSync(path.join(root, 'swap-test.txt'), 'ascii').trim().split(/\r?\n/);
assert.equal(log.at(-1), 'PASS');
const lines = log.filter(line => line.startsWith('SWAP '));
const kinds = ['fire', 'lamp'], modes = ['before', 'after'], times = [-17, 0, 50, 100];
const rows = [];
for (const kind of kinds) for (const hz of [30,60,144]) for (const ms of [37000,130900]) {
    const pair = {kind,hz,ms};
    for (const mode of modes) {
        const words = lines.shift().split(' ');
        assert.equal(words.splice(0,5).join(' '), ['SWAP',kind,'hz='+hz,'ms='+ms,'mode='+mode].join(' '));
        const values = {};
        for (const prop of ['frames','switch_rgb','switch_px','switch_ge8','peak_rgb','peak_sum','peak_px','peak_ge8','max_channel','match_ms','blocked','gone']) {
            const item = words.shift();
            assert(item.startsWith(prop+'=') && /^\d+$/.test(item.slice(prop.length+1)));
            const n = Number(item.split('=')[1]);
            assert(Number.isSafeInteger(n) && n <= 640*360*255*3);
            values[prop] = n;
        }
        assert.equal(words.length, 0);
        const v = values;
        assert.equal(v.frames, Math.ceil(hz*.32)+Math.floor(hz/6)+2);
        assert.equal(v.match_ms, hz === 144 ? 104 : 100);
        assert.equal(v.blocked+v.gone,0);
        assert(v.peak_rgb>0 && v.peak_rgb>=v.switch_rgb && v.peak_rgb>=v.peak_sum);
        assert(v.peak_px<=640*360 && v.peak_px>=v.switch_px && v.peak_px>=v.peak_ge8);
        assert(v.switch_ge8<=v.switch_px && v.switch_ge8<=v.peak_ge8 && v.max_channel<=255);
        pair[mode] = v;
    }
    assert(pair.before.switch_rgb>pair.after.switch_rgb && pair.before.switch_px>pair.after.switch_px);
    rows.push(pair);
}
assert.equal(lines.length, 0);
const samples = {};
const head = Buffer.from('P6\n640 360\n255\n');
for (const kind of kinds) {
    const key = rows.find(row=> row.kind===kind && row.hz===60 && row.ms===37000);
    samples[kind] = {};
    for (const mode of modes) {
        let prior;
        samples[kind][mode] = times.map(t => {
            const file = 'swap-'+kind+'-'+mode+'-'+(t<0?'':'+')+t+'.ppm';
            const buf = fs.readFileSync(path.join(root,file));
            assert(buf.subarray(0,head.length).equals(head));
            const pix = buf.subarray(head.length);
            assert.equal(pix.length,640*360*3);
            const points = [];
            let change = 0, moved = 0, high = 0;
            for (let i=0;i<pix.length;i+=3) {
                if(t===0) {
                    const d = [0,1,2].map(j=>Math.abs(pix[i+j]-prior[i+j]));
                    const peak = Math.max(...d);
                    change += d[0]+d[1]+d[2]; moved += peak>0; high += peak>=8;
                }
                const r=pix[i]-24, g=pix[i+1]-39, b=pix[i+2]-57;
                assert(r>=0 && g>=0 && b>=0);
                if (r+g+b>0) points.push(i/3, r, g, b);
            }
            if(t===0) assert.deepEqual([change,moved,high], [key[mode].switch_rgb,key[mode].switch_px,key[mode].switch_ge8]);
            prior = pix;
            return points;
        });
    }
    assert.deepEqual(samples[kind].before[3],samples[kind].after[3]);
}
const data = {size:[640,360], rows};
const page = String.raw`<!doctype html><html lang="ru"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Rome 01 · Смена огней</title>
<style>
*{box-sizing:border-box}body{margin:0 auto;padding:32px clamp(15px,4vw,48px);max-width:1180px;background:#121b24;color:#eef2f5;font:16px/1.53 system-ui}
a,small{color:#efc187}small{font-weight:bold;letter-spacing:.13em}h1{font:normal clamp(31px,5vw,56px)/1.07 Georgia;margin:20px 0}
p{max-width:78ch;color:#c3ced7}nav,section{display:flex;flex-wrap:wrap;gap:12px;margin:20px 0}article{flex:1 1 270px}canvas{width:100%;height:auto;display:block;margin:10px 0;border:1px solid #3d5060}
button,select{font:inherit;background:#25323e;color:#eef2f5;border:1px solid #53667b;padding:7px 12px;border-radius:6px;cursor:pointer}button[aria-pressed=true]{background:#eebd81;border-color:#eebd81;color:#17232c}
b{color:#f2c58d}#peak{font:normal clamp(22px,3vw,34px)/1.2 Georgia}label{display:flex;align-items:center;gap:9px}
table{width:100%;font-variant-numeric:tabular-nums;border-collapse:collapse;font-size:clamp(13px,2vw,16px)}td,th{padding:9px 5px;text-align:right;border-bottom:1px solid #3a4d5e}td:first-child,th:first-child{text-align:left}
</style>
<small>ROME 01 · D3D9 · 640 × 360</small>
<h1>Как сменяются огни</h1>
<p>Четыре источника делят три места. Два скрыты за стеной. Остальные видны по краям кадра. Когда правый источник обгоняет левый, искры раньше за один кадр перескакивали между ними. На первых мгновениях плавной смены вклад может падать до нуля. Через 100 мс оба варианта совпадают.</p>
<nav><label>Источник <select id="kind"><option value="fire">Пламя</option><option value="lamp">Фонарь</option></select></label>
<label>Шкала <select id="gain"><option value="12">Вклад ×12</option><option value="1">Исходная яркость</option></select></label></nav>
<nav id="time" aria-label="Время относительно смены источника"><button>−17 мс</button><button>Смена</button><button>+50 мс</button><button>+100 мс</button></nav>
<section><article>Без сглаживания<canvas width="640" height="360" id="a"></canvas><span id="ac"></span></article>
<article>Плавная смена<canvas width="640" height="360" id="b"></canvas><span id="bc"></span></article></section>
<p>Карта вклада частиц получена из значений пикселей на видеокарте. При масштабе ×12 усилена только разница с фоном. Числа ниже рассчитаны на исходных кадрах. Сверху показана первая серия при 60 кадрах/с.</p>
<h2>Скачок за один кадр</h2><b id="peak"></b>
<p>Строки показывают наибольшую сумму абсолютных изменений каналов RGB за всю последовательность. Учитываются и кадры до смены, и последующее нарастание. Две фазы отличаются начальной позицией частиц.</p>
<table><thead><tr><th>Кадров/с</th><th>Фаза</th><th>До</th><th>После</th><th>Снижение</th></tr></thead><tbody id="results"></tbody></table>
<p>Модуль запущен на синтетической сцене с проверкой перекрытия и удаления источника. Стенд изолирует частицы. Изменения освещения города и частота мерцания во время прохождения здесь не измерялись.</p>
<a href="motion.html">К материалам и движению камеры</a>
<script>
const samples=`+JSON.stringify(samples)+`, rows=`+JSON.stringify(rows)+`;
const get=id=>document.getElementById(id);
let step=2;
function render(){
 const k=get('kind').value, scale=Number(get('gain').value);
 const buttons=get('time').children;
 for(let i=0;i<buttons.length;i++)buttons[i].setAttribute('aria-pressed',String(i===step));
 for(const [id,mode] of [['a','before'],['b','after']]){
  const ctx=get(id).getContext('2d'), raw=ctx.createImageData(640,360), d=raw.data;
  for(let i=0;i<d.length;i+=4){d[i]=24;d[i+1]=39;d[i+2]=57;d[i+3]=255}
  const points=samples[k][mode][step];
  for(let i=0;i<points.length;i+=4)for(let c=0;c<3;c++)d[points[i]*4+c]+=points[i+1+c]*scale;
  ctx.putImageData(raw,0,0);
  get(id+'c').textContent='Пикселей с вкладом частиц — '+points.length/4;
 }
 const list=rows.filter(v=>v.kind===k);
 const row=list.find(v=>v.hz===60 && v.ms===37000);
 get('peak').textContent='Пик первой серии при 60 кадрах/с — '+row.before.peak_rgb+' → '+row.after.peak_rgb;
 get('results').innerHTML=list.map(v=>'<tr><td>'+v.hz+'</td><td>'+(v.ms===37000?1:2)+'</td><td>'+v.before.peak_rgb+'</td><td>'+v.after.peak_rgb+'</td><td>'+((1-v.after.peak_rgb/v.before.peak_rgb)*100).toFixed(1).replace('.',',')+' %</td></tr>').join('');
}
Array.from(get('time').children).forEach((el,i)=>el.onclick=()=>{step=i;render()});
get('kind').onchange=get('gain').onchange=render;
render();
</script></html>`;
fs.writeFileSync(metrics,JSON.stringify(data,null,2)+'\n',{flag:'wx'});
fs.writeFileSync(output,page,{flag:'wx'});
console.log('Verified 24 runs, 16 images and 4 pixel-level transitions');

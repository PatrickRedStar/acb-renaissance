// node tests/check_fade_view.cjs /private/fade.html
// Check the local PNGs and run the actual controls without a browser.
const fs=require('node:fs'),vm=require('node:vm'),zlib=require('node:zlib');
const assert=require('node:assert/strict');
const page=fs.readFileSync(process.argv[2],'utf8');
assert.ok(!/https?:|@@|fetch\(|localStorage|setTimeout\(|setInterval\(|requestAnimationFrame\(|<script\s/i.test(page));
assert.ok(page.includes('href="progress.html"'));
const scripts=Array.from(page.matchAll(/<script>([\s\S]*?)<\/script>/g));
assert.equal(scripts.length,1);
const dom=Object.create(null);
for(const [,id] of page.matchAll(/ id="(\w+)"/g)){
  assert.ok(!dom[id]);
  dom[id]={style:{setProperty(key,value){this[key]=value}},
    setAttribute(key,value){this[key]=value}};
}
for(const [,id,label] of page.matchAll(/<button id="(\w+)"[^>]*>([^<]+)<\/button>/g))dom[id].textContent=label;
dom.frame.value=page.match(/id="frame"[^>]* value="(\d+)"/)[1];
const bars=[];
dom.chart.appendChild=bar=>bars.push(bar);
let focused;
const context=vm.createContext({document:{
  getElementById:id=>dom[id],
  createElement(tag){
    assert.equal(tag,'button');
    return {style:{setProperty(key,value){this[key]=value}},
      setAttribute(key,value){this[key]=value},
      focus(){focused=this}};
  }
}});
vm.runInContext(scripts[0][1],context,{timeout:10000});
const cases=vm.runInContext('data.cases',context);
assert.equal(cases.length,3);
function png(url){
  assert.match(url,/^data:image\/png;base64,[a-zA-Z0-9+/]+=*$/);
  const raw=Buffer.from(url.slice(22),'base64');
  assert.equal(raw.subarray(0,8).toString('hex'),'89504e470d0a1a0a');
  assert.equal(raw.toString('ascii',12,16),'IHDR');
  assert.equal(raw.readUInt32BE(16),320);
  assert.equal(raw.readUInt32BE(20),180);
  assert.equal(raw[24],8);
  const channels={2:3,6:4}[raw[25]];
  assert.ok(channels,'Expected 8-bit RGB with optional alpha');
  assert.equal(raw[28],0,'Expected non-interlaced readback');
  let end=8;
  const parts=[];
  while(end<raw.length){
    const n=raw.readUInt32BE(end),type=raw.toString('ascii',end+4,end+8);
    assert.ok(end+12+n<=raw.length);
    if(type==='IDAT')parts.push(raw.subarray(end+8,end+8+n));
    end+=12+n;
    if(type==='IEND')break;
  }
  assert.equal(end,raw.length);
  assert.equal(raw.toString('ascii',end-8,end-4),'IEND');
  const stride=1+320*channels;
  const data=zlib.inflateSync(Buffer.concat(parts),{maxOutputLength:180*stride});
  assert.equal(data.length,180*stride);
  for(let i=0;i<180;i++)assert.ok(data[i*stride]<=4);
}
const active=id=>dom[id]['aria-pressed']==='true';
const num=n=>n.toLocaleString('ru-RU');
assert.equal(bars.length,33);
assert.ok(active('f1'));
assert.equal(dom.frame.value,'8');
assert.match(page,/<input id="frame" type="range" min="0" max="32" step="1" value="8">/);
let count=0;
for(const f of [1,2,3]){
  const item=cases.find(x=>x.family===f);
  assert.ok(item&&item.frames.length===33&&item.steps.length===33);
  for(const n of [item.abrupt,...item.steps])assert.ok(Number.isInteger(n)&&n>=0&&n<=320*180);
  assert.equal(item.steps[0],0);
  assert.equal(item.peak,Math.max(...item.steps));
  for(const url of item.frames){png(url);count++}
  dom['f'+f].onclick();
  for(let k=1;k<=3;k++)assert.equal(active('f'+k),k===f);
  assert.equal(dom.before.textContent,num(item.abrupt));
  assert.equal(dom.after.textContent,num(item.peak));
  const diff=item.peak-item.abrupt;
  assert.equal(dom.change.textContent,diff===0?'Одинаковые':(diff>0?'Выше на ':'Ниже на ')+num(Math.abs(diff)));
  assert.ok(dom.scale.textContent.includes(num(item.peak)));
  for(let i=0;i<33;i++){
    const expected=item.peak?100*item.steps[i]/item.peak:0;
    assert.equal(bars[i].style['--height'],expected+'%');
    assert.equal(bars[i]['aria-label'],'Кадр '+i+' · '+num(item.steps[i])+' пикс.');
  }
  function checkFrame(n){
    assert.equal(dom.frame.value,String(n));
    assert.equal(dom.anchor.textContent,n+' / 32');
    assert.equal(dom.prev.disabled,n===0);
    assert.equal(dom.next.disabled,n===32);
    assert.ok(dom.base.src===item.frames[n===0?0:32],'abrupt frame '+n);
    assert.ok(dom.trial.src===item.frames[n],'fade frame '+n);
    assert.equal(dom.baseNote.textContent,n===0?'Плоская сетка':'Полный рельеф');
    assert.equal(dom.trialNote.textContent,n===0?'Плоская сетка':n===32?'Полный рельеф':'Переход · шаг '+n);
    assert.equal(dom.marker.textContent,'Кадр '+n+' · '+num(item.steps[n])+' пикс.');
    for(let i=0;i<33;i++){
      assert.equal(bars[i]['aria-current'],String(n===i));
      assert.equal(bars[i].tabIndex,n===i?0:-1);
    }
  }
  checkFrame(8);
  for(let i=0;i<33;i++){
    dom.frame.value=String(i);
    dom.frame.oninput();
    checkFrame(i);
  }
  for(let i=31;i>=0;i--){dom.prev.onclick();checkFrame(i)}
  for(let i=1;i<=32;i++){dom.next.onclick();checkFrame(i)}
  for(let i=32;i>=0;i--){bars[i].onclick();checkFrame(i)}
  function arrow(key,n){
    let prevented=false;
    dom.chart.onkeydown({key,preventDefault(){prevented=true}});
    assert.ok(prevented&&focused===bars[n]);
    checkFrame(n);
  }
  arrow('ArrowLeft',0);
  arrow('ArrowRight',1);
  bars[32].onclick();
  arrow('ArrowRight',32);
  arrow('ArrowLeft',31);
  bars[8].onclick();
  checkFrame(8);
}
assert.equal(count,99);
console.log('PASS 99 PNGs, 3 materials, 33 frames, abrupt and smooth transitions, chart, peaks and controls');

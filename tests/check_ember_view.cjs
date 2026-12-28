// node tests/check_ember_view.cjs /private/ember.html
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
const context=vm.createContext({document:{getElementById:id=>dom[id]}});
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
assert.match(page,/<input id="frame" type="range" min="0" max="6" step="1" value="3">/);
assert.equal(new Set(cases.map(item=>item.id)).size,3);
const keys=['plain','before','after'],ordered=cases.slice().sort((a,b)=>a.id-b.id);
let count=0;
function check(index,n,mode){
  const item=ordered[index],shot=item.frames[n];
  assert.equal(dom.frame.value,String(n));
  assert.equal(dom.prev.disabled,n===0);
  assert.equal(dom.next.disabled,n===6);
  assert.equal(dom.anchor.textContent,(n+1)+' / 7');
  assert.equal(dom.source.textContent,'Кадр '+shot.i+' · 320 × 180');
  assert.equal(dom.panels.hidden,mode!=='all');
  assert.equal(dom.solo.hidden,mode==='all');
  for(const key of [...keys,'all'])assert.equal(active(key),mode===key);
  for(let i=0;i<3;i++){
    assert.equal(active('m'+i),i===index);
    assert.equal(dom['m'+i].textContent,ordered[i].title);
  }
  for(const name of ['oldPeak','newPeak','oldNet','newNet'])
    assert.equal(dom[name].textContent,item[name].toLocaleString('ru-RU'));
  for(const key of keys){
    const focus=dom['zoom_'+key];
    assert.ok(shot.x>=0 && shot.x<=280 && shot.y>=0 && shot.y<=156);
    assert.ok(focus.src===shot[key] && focus.style.left===(-100*shot.x/40)+'%' &&
        focus.style.top===(-100*shot.y/24)+'%');
    assert.ok(n || !shot.change);
    assert.equal(dom.peak.textContent,shot.change?'Максимальная разница по каналу · '+shot.change+' из 255':'Варианты совпадают');
    const img=dom['img_'+key];
    assert.ok(img.src===shot[key],key+' out of sync');
    assert.equal(img.alt,dom[key].textContent+' · '+item.title+' · кадр '+shot.i);
  }
  if(mode!=='all'){
    assert.ok(dom.focusImage.src===shot[mode],'large view out of sync');
    assert.equal(dom.focusImage.alt,dom['img_'+mode].alt);
    assert.equal(dom.caption.textContent,dom[mode].textContent);
    assert.ok(dom.flip['aria-label'].endsWith(mode==='before'?'Показать Б':'Показать А'));
  }
}
check(0,3,'before');
for(let i=0;i<3;i++){
  const item=ordered[i];
  assert.ok(Number.isSafeInteger(item.id));
  assert.ok(typeof item.title==='string'&&item.title.trim().length>0);
  assert.equal(item.frames.length,7);
  for(const peak of [item.oldPeak,item.newPeak,item.oldNet,item.newNet])assert.ok(Number.isSafeInteger(peak)&&peak>=0);
  for(const shot of item.frames){
    assert.ok(Number.isSafeInteger(shot.i)&&shot.i>=0);
    for(const key of keys){png(shot[key]);count++}
  }
  dom['m'+i].onclick();
  check(i,3,i===0?'before':'all');
  for(let n=0;n<7;n++){
    dom.frame.value=String(n);
    dom.frame.oninput();
    check(i,n,i===0&&n===0?'before':'all');
    for(const key of keys){
      dom[key].onclick();
      check(i,n,key);
      dom.flip.onclick();
      check(i,n,key==='before'?'after':'before');
      dom.flip.onclick();
      check(i,n,key==='before'?'before':'after');
    }
    dom.all.onclick();
    check(i,n,'all');
  }
  for(let n=5;n>=0;n--){dom.prev.onclick();check(i,n,'all')}
  dom.after.onclick();
  for(let n=1;n<7;n++){dom.next.onclick();check(i,n,'after')}
  dom.frame.value='3';
  dom.frame.oninput();
  check(i,3,'after');
  dom.all.onclick();
}
assert.equal(count,63);
console.log('PASS 63 PNGs, 3 materials, 7 synchronized samples, A/B switching, side-by-side views, peaks and controls');

// node tests/check_relit_view.cjs /private/relit.html
// Check the local PNGs and run the actual controls without a browser.
const fs=require('node:fs'),vm=require('node:vm'),zlib=require('node:zlib');
const assert=require('node:assert/strict');
const page=fs.readFileSync(process.argv[2],'utf8');
assert.ok(!/https?:|@@|fetch\(|localStorage|setTimeout\(|setInterval\(|requestAnimationFrame\(|<script\s/i.test(page));
assert.ok(page.includes('href="progress.html"'));
const scripts=Array.from(page.matchAll(/<script>([\s\S]*?)<\/script>/g));
assert.equal(scripts.length,1);
const dom=Object.create(null);
let focused;
for(const [,id] of page.matchAll(/ id="(\w+)"/g)){
  assert.ok(!dom[id]);
  dom[id]={focus(){focused=this},style:{setProperty(key,value){this[key]=value}},
    setAttribute(key,value){this[key]=value}};
}
for(const [,id,label] of page.matchAll(/<button id="(\w+)"[^>]*>([^<]+)<\/button>/g))dom[id].textContent=label;
dom.cut.value=page.match(/id="cut"[^>]* value="(\d+)"/)[1];
Object.assign(dom.stack,{
  getBoundingClientRect(){return {left:20,width:640}},
  setPointerCapture(id){this.captured=id},
  hasPointerCapture(id){return this.captured===id}
});
const context=vm.createContext({document:{getElementById:id=>dom[id]}});
vm.runInContext(scripts[0][1],context,{timeout:10000});
const cases=vm.runInContext('data.cases',context);
assert.equal(cases.length,4);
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
assert.match(page,/<input id="cut" type="range" min="0" max="100" step="1" value="50">/);
const modes=['before','split','after'];
function check(m,n,mode,cut){
  const item=cases[m],shot=item.frames[n];
  for(let i=0;i<4;i++){
    assert.equal(dom['m'+i].textContent,cases[i].title);
    assert.equal(active('m'+i),i===m);
  }
  for(let i=0;i<5;i++){
    assert.equal(dom['f'+i].textContent,String(item.frames[i].i));
    assert.equal(active('f'+i),i===n);
  }
  for(const key of modes)assert.equal(active(key),mode===key);
  assert.equal(dom.source.textContent,item.title+' · кадр '+shot.i);
  assert.ok(dom.imageA.src===shot.before,'A out of sync');
  assert.ok(dom.imageB.src===shot.after,'B out of sync');
  assert.equal(dom.rail.hidden,mode!=='split');
  assert.equal(dom.flip.hidden,mode==='split');
  assert.equal(dom.cut.value,String(cut));
  const pct=mode==='before'?100:mode==='after'?0:cut;
  assert.equal(dom.stack.style['--cut'],pct+'%');
  assert.equal(dom.percentage.textContent,pct+' %');
  assert.equal(dom.imageA['aria-hidden'],String(pct===0));
  assert.equal(dom.imageB['aria-hidden'],String(pct===100));
  assert.equal(dom.divider.hidden,pct===0||pct===100);
  if(mode!=='split')assert.equal(dom.flip['aria-label'],mode==='before'?'Показать Б':'Показать А');
  for(const key of ['a','b'])assert.equal(dom[key].textContent,item[key].toLocaleString('ru-RU'));
  const formatted=item.contrast.toLocaleString('ru-RU',{signDisplay:'exceptZero',maximumSignificantDigits:4});
  assert.equal(dom.contrast.textContent,formatted+' %');
}
function arrow(key,n){
  let prevented=false;
  dom.frames.onkeydown({key,preventDefault(){prevented=true}});
  assert.ok(prevented&&focused===dom['f'+n]);
}
check(0,2,'split',50);
let count=0;
for(let m=0;m<4;m++){
  const item=cases[m];
  assert.ok(typeof item.title==='string'&&item.title.trim().length);
  assert.ok(Number.isInteger(item.width)&&item.width>0);
  assert.ok(Number.isFinite(item.contrast));
  for(const n of [item.a,item.b])assert.ok(Number.isSafeInteger(n)&&n>=0);
  assert.equal(item.frames.length,5);
  dom['m'+m].onclick();
  check(m,2,'split',50);
  for(let n=0;n<5;n++){
    const shot=item.frames[n];
    assert.ok(Number.isInteger(shot.i)&&shot.i>=0);
    if(n)assert.equal(shot.i,item.frames[n-1].i+1);
    png(shot.before);png(shot.after);count+=2;
    dom['f'+n].onclick();
    check(m,n,'split',n?71:50);
    for(const cut of [0,100,50,71]){
      dom.cut.value=String(cut);
      dom.cut.oninput();
      check(m,n,'split',cut);
    }
    dom.before.onclick();
    check(m,n,'before',71);
    dom.flip.onclick();
    check(m,n,'after',71);
    dom.flip.onclick();
    check(m,n,'before',71);
    dom.after.onclick();
    check(m,n,'after',71);
    dom.split.onclick();
    check(m,n,'split',71);
  }
  arrow('ArrowRight',4);
  for(let n=3;n>=0;n--){arrow('ArrowLeft',n);check(m,n,'split',71)}
  arrow('ArrowLeft',0);
  dom.after.onclick();
  arrow('ArrowRight',1);check(m,1,'after',71);
  const point={button:0,pointerId:3,isPrimary:true,clientX:180};
  dom.stack.onpointerdown(point);
  check(m,1,'after',71);
  dom.split.onclick();
  dom.stack.onpointerdown({...point,button:1});
  check(m,1,'split',71);
  dom.stack.onpointerdown(point);
  check(m,1,'split',25);
  dom.stack.onpointermove({...point,pointerId:4,clientX:0});
  check(m,1,'split',25);
  for(const [clientX,pct] of [[900,100],[2,0],[340,50]]){
    dom.stack.onpointermove({...point,clientX});
    check(m,1,'split',pct);
  }
  dom.f2.onclick();
  check(m,2,'split',50);
}
assert.equal(count,40);
console.log('PASS 40 PNGs, 4 material/resolution pairs, 5 adjacent frames, split drag, direct A/B, contrast and counters');

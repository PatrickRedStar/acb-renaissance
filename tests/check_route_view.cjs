// node tests/check_route_view.cjs /private/route.html
// Check the local PNGs and run the actual controls without a browser.
const fs=require('node:fs'),vm=require('node:vm'),zlib=require('node:zlib');
const assert=require('node:assert/strict');
const page=fs.readFileSync(process.argv[2],'utf8');
assert.ok(!/https?:|@@|fetch\(|localStorage|setInterval\(|requestAnimationFrame\(|<script\s/i.test(page));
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
dom.cut.value=page.match(/id="cut"[^>]* value="(\d+)"/)[1];
dom.frame.value=page.match(/id="frame"[^>]* value="(\d+)"/)[1];
Object.assign(dom.stack,{
  getBoundingClientRect(){return {left:20,width:640}},
  setPointerCapture(id){this.captured=id},
  hasPointerCapture(id){return this.captured===id}
});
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
  const channels={0:1,2:3,4:2,6:4}[raw[25]];
  assert.ok(channels,'Expected 8-bit grayscale or RGB with optional alpha');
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
const compact=id=>dom[id].textContent.replace(/\s/g,'');
assert.ok(active('f1')&&active('p0')&&active('pair')&&active('c0'));
assert.equal(dom.stack.style['--cut'],'50%');
assert.equal(dom.frame.value,'2');
assert.equal(dom.anchor.textContent,'3 / 5');
let count=0;
for(const f of [1,2,3]){
  const row=cases.find(x=>x.family===f);
  assert.ok(row&&row.paths.length===2);
  for(const name of ['faces','triangles','slices'])
    assert.ok(Number.isSafeInteger(row[name])&&row[name]>0,name);
  assert.ok(row.triangles>row.faces);
  dom['f'+f].onclick();
  for(const k of [1,2,3])assert.equal(active('f'+k),k===f);
  assert.deepEqual(compact('mesh').match(/\d+/g).map(Number),[row.faces,row.triangles,row.slices]);
  for(const p of [0,1]){
    dom['p'+p].onclick();
    for(const k of [0,1])assert.equal(active('p'+k),k===p);
    const route=row.paths[p],delta=route.after-route.before;
    assert.equal(route.samples.length,5);
    for(const key of ['before','after'])assert.ok(Number.isSafeInteger(route[key])&&route[key]>=0);
    assert.equal(dom.title.textContent,dom['f'+f].textContent+' · '+dom['p'+p].textContent.toLowerCase());
    function checkFrame(n){
      assert.equal(dom.frame.value,String(n));
      assert.equal(dom.anchor.textContent,(n+1)+' / 5');
      assert.equal(dom.prev.disabled,n===0);
      assert.equal(dom.next.disabled,n===4);
      assert.equal(compact('before'),String(route.before));
      assert.equal(compact('after'),String(route.after));
      assert.equal(dom.change.textContent.replace(/(\d)\s(?=\d)/g,'$1'),delta===0?'Без изменений':(delta>0?'Больше на ':'Меньше на ')+Math.abs(delta));
      const c=active('c1')?1:0;
      const images=route.samples[n];
      for(const id of ['left','base'])assert.ok(dom[id].src===images[2*c],id);
      for(const id of ['right','trial'])assert.ok(dom[id].src===images[2*c+1],id);
      assert.equal(dom.baseNote.textContent,dom['c'+c].textContent+' · '+dom.anchor.textContent);
      assert.equal(dom.trialNote.textContent,dom.baseNote.textContent);
      assert.equal(dom.trialLabel.textContent,dom.splitLabel.textContent);
      assert.equal(dom.trialLabel.textContent,'С адаптером');
    }
    for(let n=0;n<5;n++){
      const images=route.samples[n];
      assert.equal(images.length,4);
      images.forEach(png);
      count+=4;
      dom.frame.value=String(n);
      dom.frame.oninput();
      checkFrame(n);
      for(const split of [false,true]){
        dom[split?'split':'pair'].onclick();
        assert.equal(dom.panels.hidden,split);
        assert.equal(dom.overlay.hidden,!split);
        assert.equal(active('pair'),!split);
        assert.equal(active('split'),split);
        for(const c of [0,1]){
          dom['c'+c].onclick();
          for(const k of [0,1])assert.equal(active('c'+k),k===c);
          assert.equal(dom.depth.hidden,!c);
          checkFrame(n);
          for(const position of [0,50,100]){
            dom.cut.value=String(position);
            dom.cut.oninput();
            assert.equal(dom.stack.style['--cut'],position+'%');
            assert.equal(dom.percentage.textContent,position+' %');
          }
        }
      }
    }
    for(let n=3;n>=0;n--){dom.prev.onclick();checkFrame(n)}
    for(let n=1;n<5;n++){dom.next.onclick();checkFrame(n)}
  }
}
const point={button:0,pointerId:3,isPrimary:true,clientX:180};
dom.stack.onpointerdown(point);
assert.equal(dom.stack.style['--cut'],'25%');
dom.stack.onpointermove({...point,pointerId:4,clientX:2});
assert.equal(dom.stack.style['--cut'],'25%');
for(const [x,pct] of [[2,0],[340,50],[900,100]]){
  dom.stack.onpointermove({...point,clientX:x});
  assert.equal(dom.stack.style['--cut'],pct+'%');
}
assert.equal(count,120);
console.log('PASS 120 PNGs, 3 materials, 2 routes, 5 keyframes, paired and split views, both buffers and counters');

// node tests/check_road_view.cjs /private/road.html
// Check the local PNGs and run the actual controls without a browser.
const fs=require('node:fs'),vm=require('node:vm'),zlib=require('node:zlib');
const assert=require('node:assert/strict');
const page=fs.readFileSync(process.argv[2],'utf8');
assert.ok(!/https?:|@@|fetch\(|localStorage|<script\s/i.test(page));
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
dom.heat.checked=false;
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
  assert.ok(raw[25]===2||raw[25]===6,'Expected RGB or RGBA');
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
  const stride=1+320*(raw[25]===2?3:4);
  const data=zlib.inflateSync(Buffer.concat(parts),{maxOutputLength:180*stride});
  assert.equal(data.length,180*stride);
  for(let i=0;i<180;i++)assert.ok(data[i*stride]<=4);
  assert.ok(data.some((x,i)=>i%stride!==0&&x!==0),'Empty PNG');
}
const active=id=>dom[id]['aria-pressed']==='true';
const number=id=>Number(dom[id].textContent.replace(/\s|мм/g,'').replace(',','.'));
assert.ok(active('f1')&&active('a1')&&active('pair')&&active('s1'));
assert.equal(dom.stack.style['--cut'],'50%');
let count=0;
for(const f of [1,2,3]){
  const row=cases.find(x=>x.family===f);
  assert.ok(row&&row.views.length===3);
  for(const name of ['faces','vertices','triangles','above4','above9'])
    assert.ok(Number.isInteger(row[name])&&row[name]>=0,name);
  assert.ok(row.faces>0&&row.triangles>row.faces&&row.vertices>0);
  assert.ok(row.above4>=row.above9&&Number.isFinite(row.peak_mm)&&row.peak_mm>=0);
  dom['f'+f].onclick();
  for(const k of [1,2,3])assert.equal(active('f'+k),k===f);
  assert.equal(number('low'),row.above4);
  assert.equal(number('high'),row.above9);
  assert.ok(Math.abs(number('peak')-row.peak_mm)<.00501);
  const mesh=dom.mesh.textContent.replace(/\s/g,'').match(/\d+/g).map(Number);
  assert.deepEqual(mesh,[row.faces,row.triangles,row.vertices]);
  for(const a of [0,1,2]){
    dom['a'+a].onclick();
    for(const k of [0,1,2])assert.equal(active('a'+k),k===a);
    const images=row.views[a];
    assert.equal(images.length,5);
    images.forEach(png);
    count+=5;
    assert.equal(dom.title.textContent,dom['f'+f].textContent+' · '+dom['a'+a].textContent.toLowerCase());
    for(const split of [false,true]){
      dom[split?'split':'pair'].onclick();
      assert.equal(dom.panels.hidden,split);
      assert.equal(dom.overlay.hidden,!split);
      assert.equal(active('pair'),!split);
      assert.equal(active('split'),split);
      for(const filter of [0,1,2])for(const heat of [false,true]){
        dom['s'+filter].onclick();
        assert.ok(active('s'+filter));
        assert.ok(dom.score.textContent.replace(/\s/g,'').includes(String(row.events[filter][1])));
        dom.heat.checked=heat;
        dom.heat.onchange();
        assert.equal(dom.legend.hidden,!heat);
        for(const id of ['left','base'])assert.ok(dom[id].src===images[0],id);
        for(const id of ['right','trial'])assert.ok(dom[id].src===images[heat?2:[1,3,4][filter]],id);
        assert.equal(dom.trialLabel.textContent,heat?'Карта высоты':'Новый рельеф');
        assert.equal(dom.trialLabel.textContent,dom.splitLabel.textContent);
        for(const n of [0,50,100]){
          dom.cut.value=String(n);
          dom.cut.oninput();
          assert.equal(dom.stack.style['--cut'],n+'%');
          assert.equal(dom.percentage.textContent,n+' %');
        }
      }
    }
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
assert.equal(count,45);
console.log('PASS 45 PNGs, 3 materials, 3 angles, 3 filters, paired and split views, height maps and controls');

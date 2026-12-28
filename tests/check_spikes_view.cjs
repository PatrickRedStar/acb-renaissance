// node tests/check_spikes_view.cjs /private/spikes.html
// Check the local PNGs and run the actual controls without a browser.
const fs=require('node:fs'),vm=require('node:vm'),zlib=require('node:zlib');
const assert=require('node:assert/strict');
const page=fs.readFileSync(process.argv[2],'utf8');
assert.ok(!/https?:|__SPIKES__|fetch\(|localStorage|setTimeout\(|setInterval\(|requestAnimationFrame\(|<script\s/i.test(page));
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
const context=vm.createContext({document:{getElementById:id=>dom[id]}});
vm.runInContext(scripts[0][1],context,{timeout:10000});
const data=vm.runInContext('data',context);
assert.match(data.candidate,/^[a-f0-9]{7,128}$/i);
assert.equal(dom.candidate.title,data.candidate);
assert.equal(data.rows.length,32);
function png(url,side){
  assert.match(url,/^data:image\/png;base64,[a-zA-Z0-9+/]+=*$/);
  const raw=Buffer.from(url.slice(22),'base64');
  assert.equal(raw.subarray(0,8).toString('hex'),'89504e470d0a1a0a');
  assert.equal(raw.toString('ascii',12,16),'IHDR');
  assert.equal(raw.readUInt32BE(16),side);
  assert.equal(raw.readUInt32BE(20),side);
  const channels={0:1,2:3,3:1,4:2,6:4}[raw[25]];
  assert.ok(channels&&([0,3].includes(raw[25])?[1,2,4,8].includes(raw[24]):raw[24]===8));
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
  const stride=1+Math.ceil(side*raw[24]*channels/8);
  const data=zlib.inflateSync(Buffer.concat(parts),{maxOutputLength:side*stride});
  assert.equal(data.length,side*stride);
  for(let i=0;i<side;i++)assert.ok(data[i*stride]<=4);
}
const active=id=>dom[id]['aria-pressed']==='true';
const sizes=['large','near','half'],modes=['both','old','new'];
const get=(id,axis)=>data.rows.find(item=>item.id===id&&item.axis===axis);
let count=0;
function check(id,axis,size,mode){
  const row=get(id,axis);
  const heads=row.heads===1?'Один колос':'Два колоса';
  assert.equal(dom.sample.textContent,'Образец '+id+' из 16 · '+heads.toLowerCase());
  assert.equal(dom.newLabel.textContent,'Б · '+heads);
  assert.equal(dom.prev.disabled,id===1);
  assert.equal(dom.next.disabled,id===16);
  for(let n=1;n<=16;n++)assert.equal(active('s'+n),n===id);
  for(let n=1;n<=2;n++)assert.equal(active('a'+n),n===axis);
  for(const key of sizes)assert.equal(active(key),key===size);
  for(const key of modes)assert.equal(active(key),key===mode);
  assert.equal(dom.pair.className.includes('single'),mode!=='both');
  assert.equal(dom.pair.className.includes('crop'),size!=='large');
  assert.ok(dom.note.textContent.includes(size==='large'?'640 × 640':size==='near'?'4 м':'6 м'));
  for(const key of ['old','new']){
    const side=row[key];
    assert.equal(dom[key+'Panel'].hidden,mode!=='both'&&mode!==key);
    assert.ok(dom[key+'Image'].src===side[size],'Out of sync '+key+' '+id+'/'+axis+' '+size);
    assert.ok(dom[key+'Image'].alt.includes(dom['a'+axis].textContent));
    const [front,back,both]=side.depth;
    const values={front,back,both,visible:side.visible,mid:side.mid,pulses:side.pulses};
    for(const [field,n] of Object.entries(values))
      assert.equal(dom[key+'_'+field].textContent,n.toLocaleString('ru-RU'));
  }
}
check(1,1,'large','both');
for(let id=1;id<=16;id++){
  dom['s'+id].onclick();
  for(let axis=1;axis<=2;axis++){
    const row=get(id,axis);
    assert.ok(row&&(row.heads===1||row.heads===2));
    assert.equal(row.heads,get(id,1).heads);
    dom['a'+axis].onclick();
    for(const key of ['old','new']){
      const side=row[key];
      assert.equal(side.depth.length,3);
      for(const value of [side.pulses,side.visible,side.mid,...side.depth])
        assert.ok(Number.isSafeInteger(value)&&value>=0);
      assert.ok(side.visible<=192*192&&side.mid<=192*192);
      const [front,back,both]=side.depth;
      assert.ok(both<=Math.min(front,back)&&front+back-both<=640*640);
      for(const size of sizes){
        png(side[size],size==='large'?640:192);
        count++;
      }
    }
    for(const size of sizes){
      dom[size].onclick();
      for(const mode of modes){
        dom[mode].onclick();
        check(id,axis,size,mode);
      }
      for(const key of ['old','new']){
        dom.both.onclick();
        dom[key+'Zoom'].onclick();
        check(id,axis,size,key);
        assert.equal(focused,dom[key+'Zoom']);
        dom[key+'Zoom'].onclick();
        const other=key==='old'?'new':'old';
        check(id,axis,size,other);
        assert.equal(focused,dom[other+'Zoom']);
      }
    }
  }
}
dom.both.onclick();
for(let id=15;id>=1;id--){dom.prev.onclick();check(id,2,'half','both')}
for(let id=2;id<=16;id++){dom.next.onclick();check(id,2,'half','both')}
for(const [key,id] of [['ArrowRight',16],['ArrowLeft',15],['ArrowRight',16]]){
  let prevented=false;
  dom.choices.onkeydown({key,preventDefault(){prevented=true}});
  assert.ok(prevented&&focused===dom['s'+id]);
  check(id,2,'half','both');
}
assert.equal(count,192);
console.log('PASS 192 PNG masks, 16 plants, two views, three scales, A/B switching, depth and motion counts');

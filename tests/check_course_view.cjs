// Run the offline comparison without a browser. Optionally write RGBA strips locally.
const fs=require("node:fs"),vm=require("node:vm"),assert=require("node:assert/strict");
const doc=fs.readFileSync(process.argv[2],"utf8");
const metrics=JSON.parse(fs.readFileSync(process.argv[3],"utf8"));
assert(!doc.includes("@@"));
const js=doc.split("<script>")[1].split("</script>")[0];
const ui={};
for(const m of doc.matchAll(/ id="(\w+)"/g)){
  ui[m[1]]={style:{},addEventListener(key,fn){this[key]=fn}};
}
for(const m of doc.matchAll(/value="(\d+)" id="(\w+)"/g))ui[m[2]].value=+m[1];
for(const id of ["prev","next","plot"]){
  Object.assign(ui[id],{width:820,height:257,clientWidth:840,
    getContext(){return this},createImageData(w,h){return {data:new Uint8ClampedArray(w*h*4)}},
    putImageData(img){this.pixels=Buffer.from(img.data)},
    beginPath(){},moveTo(x,y){assert(Number.isFinite(x+y))},lineTo(x,y){this.moveTo(x,y)},
    stroke(){},fillText(){},setLineDash(){},getBoundingClientRect(){return {left:20,width:820,top:15,height:257}}});
}
const ctx=vm.createContext({document:{getElementById:id=>ui[id]},window:{addEventListener(){}},atob});
ui.colour.checked=ui.across.checked=true;
vm.runInContext(js,ctx);
assert.deepEqual(JSON.parse(vm.runInContext('JSON.stringify(info)',ctx)),metrics);
assert.equal(ui.build.textContent,'ROME 01 · '+metrics.candidate.slice(0,12));
const first=ui.prev.pixels,second=ui.next.pixels;
if(process.argv[4])fs.writeFileSync(process.argv[4],Buffer.concat([first,second]));
assert.notDeepEqual(first,second);
ui.colour.checked=false;ui.colour.change();
assert(!first.equals(ui.prev.pixels) && !second.equals(ui.next.pixels));
const changes=[];
for(const across of [true,false]){
ui.across.checked=across;ui.across.change();
assert.equal(ui.cut.max,across?257:128);
if(across){
  for(const clientY of [15,272]){
    ui.next.pointerdown({target:ui.next,clientY});
    assert.equal(+ui.cut.value,clientY===15?1:257);
    assert.equal(ui.newMark.style.top,ui.oldMark.style.top);
  }
}
for(const row of [1,2,3,4]){
  ui.row.value=row;ui.row.input();
  let shadow;
  for(const angle of [4,11,65]){
    ui.sun.value=angle;ui.sun.input();
    const a=ui.prev.pixels,b=ui.next.pixels;
    assert.equal(a.length,4*820*257);
    if(shadow)assert(!shadow.equals(b));
    shadow=b;
    let n=0;
    for(let i=0;i<a.length;i+=4){
      if(a[i+3]!==255||b[i+3]!==255)throw Error('Missing data');
      n+=Math.abs(a[i]-b[i])>=8;
    }
    assert(n>1000);
    changes.push(n);
  }
  for(const cut of [1,32,64,96,128]){
    ui.cut.value=cut;ui.cut.input();
    assert(!ui.gap.textContent.includes("NaN"));
  }
}
}
for(const clientX of [20,840]){
  ui.prev.pointerdown({target:ui.prev,clientX});
  assert.equal(+ui.cut.value,clientX===20?1:128);
  assert.equal(ui.newMark.style.left,ui.oldMark.style.left);
}
console.log("PASS",changes.length,"views,",Math.min(...changes),"to",Math.max(...changes),"different samples (red delta >=8)");

// Execute the offline projection and controls, without opening a desktop window.
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict')
const page=fs.readFileSync(process.argv[2],'utf8')
assert.ok(!/https?:|@@|fetch\(|localStorage|<script\s/i.test(page))
const script=page.match(/<script>([\s\S]+?)<\/script>/)[1]
const ctx={createImageData(w,h){return {data:new Uint8ClampedArray(w*h*4)}},
  putImageData(){},fillRect(){},clearRect(){},fillText(){},beginPath(){},lineTo(){},moveTo(){},stroke(){}}
const dom={},bands=Array.from({length:3},(_,i)=>({dataset:{band:String(i)},setAttribute(k,v){this[k]=v}}))
for(const [,k] of page.matchAll(/ id="(\w+)"/g))dom[k]={getContext(){return ctx}}
Object.assign(dom.surface,{width:1200,height:340})
for(const k of ['view','sun','dist','split']){
  dom[k].value=page.match(new RegExp('value="([.0-9]+)"[^>]* id="'+k+'"'))[1]
}
const context=vm.createContext({Math,Uint8Array,Float32Array,document:{getElementById(k){return dom[k]},querySelectorAll(){return bands},
    querySelector(k){return dom[k]??={}}},atob,requestAnimationFrame(f){f()}})
const run=s=>vm.runInContext(s,context,{timeout:40000})
run(script)
const images=run('images')
const count=()=>{
  const [a,b]=images.map(x=>x.data)
  let changed=0,covered=0
  for(let i=0;i<a.length;i+=4){
    if(a[i+3]!==255||b[i+3]!==255)throw new Error('Transparent preview')
    changed+=Math.abs(a[i]-b[i])>2
    covered+=b[i]!==29
  }
  assert.ok(covered>40000)
  return changed
}
for(const button of bands){
  button.onclick()
  assert.equal(button['aria-pressed'],'true')
  assert.match(dom.depth.textContent,/D3D9/)
  const n=count()
  assert.ok(n>1000,'expected visibly different meshes')
  dom.plain.checked=true;dom.sun.value=168;dom.view.value=70;dom.sun.oninput()
  assert.ok(count()>1000)
  dom.dist.value=10;dom.dist.oninput()
  assert.equal(count(),0)
  assert.ok(!dom.sliceText.textContent.includes('NaN'))
  dom.dist.value=5;dom.view.value=51;dom.sun.value=14;dom.plain.checked=false;dom.view.oninput()
  assert.equal(count(),n)
  console.log(button.dataset.band,n)
}
for(const x of [0,50,100]){dom.split.value=x;dom.split.oninput()}

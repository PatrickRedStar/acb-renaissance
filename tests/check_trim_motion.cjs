// Read and present each archived D3D9 sample through the actual viewer code.
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict')
const page=fs.readFileSync(process.argv[2],'utf8')
assert.ok(!/https?:|@@|fetch\(|localStorage|<script\s/i.test(page))
const script=page.split('<script>')[1].split('</script>')[0]
const dom={},buttons=[0,1,2].map(b=>({dataset:{band:b},setAttribute(k,v){this[k]=v}}))
let reads=0
for(const [,k] of page.matchAll(/ id="(\w+)"/g))dom[k]={getContext(){return {
  createImageData(w,h){return {data:new Uint8ClampedArray(w*h*4)}},
  putImageData(img){
    assert.equal(img.data.length,230400)
    let lit=0
    for(let i=0;i<img.data.length;i+=4){
      if(img.data[i+3]!==255)throw new Error('invisible readback')
      lit+=img.data[i]>0
    }
    assert.ok(lit>1200)
    reads++
  }
}}}
dom.path.value='1';dom.frame.value='4'
const context=vm.createContext({document:{getElementById(k){return dom[k]},querySelectorAll(){return buttons}},
   atob,Blob,Response,DecompressionStream,Uint8Array})
async function run(){
  await vm.runInContext(script,context,{timeout:10000})
  const cells=vm.runInContext('data.rows',context)
  assert.equal(cells.length,12)
  assert.equal(vm.runInContext('data.panels.length',context),324)
  for(const b of buttons){
    await b.onclick()
    assert.equal(b['aria-pressed'],'true')
    for(let path=0;path<4;path++){
      dom.path.value=String(path)
      await dom.path.onchange()
      for(let f=0;f<=8;f++){
        dom.frame.value=String(f)
        const n=reads
        await dom.frame.oninput()
        assert.equal(reads-n,3)
        assert.equal(dom.pose.textContent,'Кадр '+(8*f+1)+' / 65')
        assert.equal(Number(dom.m2.textContent.replace(/\s/g,'')),cells[b.dataset.band*4+path].ge8[3])
      }
    }
  }
  await dom.next.onclick();assert.equal(+dom.frame.value,8)
  await dom.back.onclick();assert.equal(+dom.frame.value,7)
  console.log('324 visible readbacks and controls OK')
}
run().catch(e=>{console.error(e.message);process.exitCode=1})

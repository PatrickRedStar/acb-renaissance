// Check raw D3D9 samples, controls, visual difference and the motion table.
const fs=require('node:fs'),vm=require('node:vm'),crypto=require('node:crypto'),assert=require('node:assert/strict');
const html=fs.readFileSync(process.argv[2],'utf8');
const report=JSON.parse(fs.readFileSync(process.argv[3],'utf8'));
const sha=raw=>crypto.createHash('sha256').update(raw).digest('hex');
assert.equal(sha(html),report.viewer_sha256);
delete report.viewer_sha256;
assert(!html.includes('@@'));
const elements={};
for(const m of html.matchAll(/ id="(\w+)"/g)){
  elements[m[1]]={addEventListener(key,fn){this[key]=fn},setAttribute(key,v){this[key]=v},
    replaceChildren(){this.rows=[]},
    insertRow(){const row={cells:[],insertCell(){const c={};this.cells.push(c);return c}};
      this.rows.push(row);return row},
    getContext(){return this},createImageData(w,h){return {data:new Uint8ClampedArray(w*h*4)}},
    putImageData(img){this.pixels=img.data}};
}
const {sun,pick,left,right,difference,results}=elements;
pick.value='f0359df5';sun.value='main';
const ctx=vm.createContext({document:{getElementById:k=>elements[k]},atob,Math});
vm.runInContext(html.split('<script>')[1].split('</script>')[0],ctx);
assert.deepEqual(JSON.parse(vm.runInContext('JSON.stringify(data)',ctx)),report);
let warnings=0,runs=0;
for(const [light,info] of Object.entries(report.lights)){
  sun.value=light;sun.change();
  for(const key of Object.keys(report.materials)){
    pick.value=key;pick.change();
    assert.equal(results.rows.length,6);
    warnings+=results.rows.filter(row=>row.className==='warn').length;
    const a=left.pixels,b=right.pixels;
    const picture=Buffer.alloc(1024*512*3);
    difference.click();
    assert.equal(difference['aria-pressed'],'true');
    for(let i=0;i<512*512;i++){
      const index=3*(Math.floor(i/512)*1024+i%512);
      for(let j=0;j<3;j++){
        const d=4*i+j;
        picture[index+j]=a[d];picture[index+j+1536]=b[d];
        assert.equal(right.pixels[d],Math.min(255,8*Math.abs(b[d]-a[d])));
      }
      assert.equal(a[4*i+3]+b[4*i+3],510);
    }
    const raw=Buffer.concat([Buffer.from('P6\n1024 512\n255\n'),picture]);
    assert.equal(sha(raw),info.images[key]);
    difference.click();assert.deepEqual(right.pixels,b);runs++;
  }
}
assert.equal(warnings,Object.values(report.lights).flatMap(lt=>lt.samples).filter(
  sample=>sample.after>sample.before||sample.peak>sample.old_peak).length);
assert.equal(runs,12);
console.log('PASS',runs,'pairs match the D3D9 readbacks,',warnings,'flagged motion rows');

// Exercise the offline viewer on private measurements, without opening a window.
const fs=require("node:fs"),vm=require("node:vm"),assert=require("node:assert/strict");
const doc=fs.readFileSync(process.argv[2],"utf8");
const data=doc.split('id="data" type="application/json">')[1].split('</script>')[0];
const sites=JSON.parse(data),body=doc.split('<script>')[1].split('</script>')[0];
const metrics=JSON.parse(fs.readFileSync(process.argv[3],"utf8"));
assert(!doc.includes('@@') && doc.includes(metrics.candidate.slice(0,12)));
assert.equal(sites.length,24);
const ui={};
for(const m of doc.matchAll(/ id="(\w+)"/g)){
  ui[m[1]]={value:0,options:[],add(o){this.options.push(o)}};
}
ui.data.textContent=data;
for(const id of ['oldMask','newMask','oldMesh','newMesh']){
  ui[id]={width:640,height:360,getContext(){return this},
    createImageData(w,h){return {data:new Uint8ClampedArray(w*h*4)}},
    putImageData(frame){this.image=frame.data},
    fillRect(x,y,w,h){
      assert(x>=0 && y>=0 && w>0 && h>0 && x+w<=640 && y+h<=360);
      if(w===640)this.area=0;else this.area+=w*h/16;
    }};
}
Object.assign(ui.sun,{value:-42});ui.pitch.value=28;
vm.runInNewContext(body,{atob,Uint8ClampedArray,Float32Array,
  document:{getElementById:id=>ui[id]},Option:function(text,value){this.text=text;this.value=value}});
assert.equal(ui.key.options.length,24);assert.equal(ui.axis.options.length,8);
const field=side=>ui[side+'Mesh'].image;
assert.notDeepEqual(field('old'),field('new'));
assert(ui.oldMask.area>0 && ui.newMask.area>0);
const first=field('new');
ui.sun.value=121;ui.sun.oninput();assert.notDeepEqual(first,field('new'));
ui.sun.value=-42;
function inspect(id){
  const rgb=field(id);
  let count=0;
  for(let i=0;i<rgb.length;i+=4){
    if(rgb[i]===38 && rgb[i+1]===44 && rgb[i+2]===38)continue;
    const px=i/4;
    assert(px%640>0 && px%640<639 && px>=640 && px<640*359);
    count++;
  }
  return count;
}
for(let i=0;i<sites.length;i++){
  const item=sites[i];
  assert.equal(item.masks.length,24);
  for(const [key,mesh] of Object.entries({before:item.before,after:item.after})){
    assert.equal(mesh.length,25);
    for(const v of mesh)assert(v.length===10 && v.every(Number.isFinite));
    for(let j=0;j<24;j++){
      const rows=item.masks[j][key==='before'?0:1];
      assert(rows[0] && rows[1] && !rows[65]);
      for(const row of rows){
        const decoded=Buffer.from(row,'base64');
        assert.equal(decoded.length%3,0);
        for(let k=0;k<decoded.length;k+=3)
          assert(decoded[k]>0 && decoded[k]+decoded[k+2]<160 && decoded[k+1]>=40 && decoded[k+1]<130);
      }
    }
  }
  ui.key.value=i;ui.axis.value=i%8;ui.grade.value=i%3;ui.pitch.value=[0,28,75][(i%3+Math.floor(i/3))%3];
  ui.distance.value=0;ui.key.oninput();
  assert(inspect('old')>0 && inspect('new')>0);
  ui.distance.value=1;ui.distance.oninput();assert(ui.oldMask.area>0 && ui.newMask.area>0);
  ui.distance.value=65;ui.distance.oninput();
  assert.equal(inspect('old')+inspect('new')+ui.newMask.area+ui.oldMask.area,0);
}
for(const [group,start] of [['primary',0],['holdout',12]]){
  for(const [grade,name] of ['flat','up','down'].entries()){
    for(const [which,record] of ['before','after'].entries()){
      let pixels=0;
      for(const site of sites.slice(start,start+12))for(let i=0;i<8;i++){
        const run=Buffer.from(site.masks[3*i+grade][which][0],'base64');
        for(let j=2;j<run.length;j+=3)pixels+=run[j];
      }
      assert.equal(pixels,metrics[group][name][record].close);
    }
  }
}
console.log("Verified 24 meshes per build, 576 matched views and 76,032 displayed masks.");

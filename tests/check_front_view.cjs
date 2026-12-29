'use strict';
// No DOM, WebGL or browser. Exercise the exact scan and light functions.
const fs=require('node:fs'),vm=require('node:vm'),path=require('node:path');
const assert=require('node:assert/strict');
const html=fs.readFileSync(path.join(__dirname,'../tools/front_view.html'),'utf8');
assert.equal(html.split('@@MESH@@').length,2);
const scripts=Array.from(html.matchAll(/<script[^>]*>([\s\S]*?)<\/script>/g),m=>m[1]);
assert.equal(scripts.length,2);
new vm.Script(scripts.join('\n').replace('@@MESH@@','{v:[],i:[]}'));
const scene=vm.runInNewContext(scripts[0]+'\n;({scan,surface,inspection})');
// Duplicate all vertices between adjacent triangles. Ramp from 0 to 4 mm
// and back over 8 mm. Exact ray overlap and shadow are known analytically.
const mesh={v:[],i:[]};
function tri(...points){
  for(const p of points){mesh.i.push(mesh.v.length/3);mesh.v.push(...p)}
}
for(const [x0,h0,x1,h1] of [[-16,0,-4,0],[-4,0,0,4],[0,4,4,0],[4,0,16,0]]){
  const a=[x0,-8,h0],b=[x1,-8,h1],c=[x0,8,h0],d=[x1,8,h1];
  tri(a,b,c);tri(d,c,b);
}
const w=320,h=160,grid=scene.scan(mesh,w,h);
function draw(angle,light,dir,mode='full'){
  const rgba=new Uint8ClampedArray(w*h*4);
  const image=scene.surface(grid,angle,light,dir,mode,rgba);
  assert(image.depth.every(v=>Number.isFinite(v)&&v>=0&&v<=4));
  assert(rgba.every((c,k)=>k%4!==3||c===255));
  return {...image,rgba};
}
const flat=draw(70,5,1,'flat');
assert(flat.depth.every(x=>x===0)&&flat.shade.every(x=>x===0));
const a=draw(0,30,1),b=draw(0,30,-1);
assert(a.shade[220] && !a.shade[240]); // shadow ends at x=4/tan(30°)
assert(!a.shade[100] && b.shade[100]);
assert(a.rgba[140*4]>b.rgba[140*4]);
assert(draw(0,60,1).shade.every(x=>x===0));
for(const sign of [-1,1]){
  const side=draw(sign*70,5,1);
  const expected=160-40*Math.tan(sign*70*Math.PI/180);
  const line=side.depth.slice(0,w);
  assert(Math.abs(line.indexOf(Math.max(...line))+.5-expected)<1);
  // The apex occludes the plane at q=-5 (or +5 from the opposite side).
  assert(line[160-50*sign]>2 && line[160+50*sign]===0);
  const split=draw(sign*70,5,1,'split');
  for(let k=0;k<w;k++)assert.equal(split.depth[k],k<w/2?0:line[k]);
}
const rotated={i:mesh.i,v:mesh.v.map((q,i,v)=>i%3===0?v[i+1]:i%3===1?-v[i-1]:q)};
const vertical=scene.scan(rotated,h,w);
const top=scene.surface(vertical,0,30,2,'full',new Uint8ClampedArray(w*h*4));
assert(top.shade[220*h] && !top.shade[240*h] && !top.shade[100*h]);
assert(top.depth.every(x=>Number.isFinite(x) && x>=0 && x<=4));
assert.throws(()=>scene.scan({v:mesh.v,i:[0,1,mesh.v.length]},w,h));
// The same screen point must always use the selected mesh in both the
// numeric section and its lit pixel. Use a second, steeper synthetic apex.
const trim={...mesh,r:mesh.v.filter((_,k)=>k%3===2)};
const filtered={...trim,v:mesh.v.map((q,k)=>k%3===2?q/2:q)};
const plain=scene.inspection(mesh,w,h),model=scene.inspection(filtered,w,h);
assert(!plain.trim&&model.trim);
function shot(variant,mode,eye,light,dir){
  const rgba=new Uint8ClampedArray(w*h*4);
  return {...variant.draw(eye,light,dir,mode,rgba),rgba};
}
function equal(left,right){
  for(const name of ['depth','shade','rgba'])assert.deepEqual(left[name],right[name]);
}
for(const [eye,light,dir] of [[0,30,1],[70,5,-1],[-70,5,1],[17,7,2]]){
  const original=shot(plain,'full',eye,light,dir);
  const raw=shot(model,'raw',eye,light,dir);
  const smooth=shot(model,'full',eye,light,dir);
  const reference=shot(model,'flat',eye,light,dir);
  const split=shot(model,'split',eye,light,dir);
  equal(original,raw);
  equal(reference,shot(plain,'flat',eye,light,dir));
  equal(smooth,shot(model,'full',eye,light,dir));
  equal(raw,shot(model,'raw',eye,light,dir));
  equal(split,shot(model,'split',eye,light,dir));
  assert.notDeepEqual(smooth.depth,raw.depth);
  assert.notDeepEqual(smooth.rgba,raw.rgba);
  assert(smooth.depth.every(z=>z>=0&&z<=2));
  for(let i=0;i<w*h;i++){
    const source=i%w<w/2?raw:smooth;
    assert.equal(split.depth[i],source.depth[i]);
    assert.equal(split.shade[i],source.shade[i]);
    for(let j=4*i;j<4*i+4;j++)assert.equal(split.rgba[j],source.rgba[j]);
  }
}
assert.throws(()=>shot(plain,'raw',0,30,1));
for(const r of [[],null,trim.r.map(()=>NaN),trim.r.map(()=>4.1),trim.r.map(()=>-1)]){
  assert.throws(()=>scene.inspection({...filtered,r},w,h));
}
console.log('PASS raw/filtered/flat, shared topology, divider, profile guards, syntax, flat reference, mirrored light, shadow length, near hit, ±70°, split and index guard');

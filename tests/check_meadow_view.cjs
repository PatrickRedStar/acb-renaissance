/* Offline UI smoke test. Every mask run must match the D3D9 readback. */
'use strict';
const fs=require('node:fs'),vm=require('node:vm'),path=require('node:path'),assert=require('node:assert/strict');
const [page,before,after]=process.argv.slice(2);
const html=fs.readFileSync(page,'utf8');
const els={};
for(const m of html.matchAll(/id="(\w+)"/g))els[m[1]]={};
for(const [id,n] of [['pick',3],['where',2]]){
    els[id].children=Array.from({length:n},()=>({setAttribute(k,x){this[k]=x;}}));
}
els.lod.value='100';els.angle.value='3';els.dist.value='28';
const noop=()=>{};
for(const id of ['before','after','chart']){
    const mask=Buffer.alloc(640*640);
    els[id].mask=mask;
    els[id].getContext=()=>({beginPath:noop,moveTo:noop,lineTo:noop,stroke:noop,
        clearRect(){if(id!=='chart')mask.fill(0);},
        fillRect(x,y,w,h){
            if(id==='chart')return;
            assert(h===1 && y>=0 && y<640 && x>=0 && x+w<=640);
            mask.fill(255,640*y+x,640*y+x+w);
        }});
}
vm.runInNewContext(html.split('<script>')[1].split('</script>')[0],{document:{getElementById:k=>els[k]}},{timeout:2000});
let checks=0;
for(const [j,kind] of ['flower','herb','stone'].entries()){
    els.pick.children[j].onclick();
    for(const [d,dist] of ['near','half'].entries()){
        els.where.children[d].onclick();
        for(const [id,dir] of [['before',before],['after',after]]){
            const f=fs.readFileSync(path.join(dir,kind+'-'+dist+'.ppm'));
            const px=f.subarray(f.length-3*640*640);
            for(let i=0;i<640*640;i++)assert.equal(els[id].mask[i],px[3*i]);
        }
    }
    for(const axis of [0,1,2,3,4]) for(const lod of [100,40]){
        els.angle.value=String(axis);els.lod.value=String(lod);
        els.angle.onchange();els.lod.onchange();
        for(let i=0;i<=64;i++){
            els.dist.value=String(i);els.dist.oninput();
            assert(!/NaN|undefined|Infinity/.test(els.step.textContent+els.totals.textContent));
            assert(els.step.textContent.startsWith((4+i/16).toFixed(2).replace('.',',')));
            if(i===64)assert(els.step.textContent.endsWith('0 → 0'));
            checks++;
        }
    }
}
console.log('Verified 12 masks and',checks,'measurement steps');

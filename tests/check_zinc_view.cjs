// Check all historical pairings and quantitative rows against raw private readbacks.
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
const path=require('node:path');
const [page,lab]=process.argv.slice(2);
const html=fs.readFileSync(page,'utf8');
const frames=fs.readFileSync(path.join(lab,'planes.rgb'));
const rows=fs.readFileSync(path.join(lab,'zinc.jsonl'),'utf8').trim().split('\n').map(s=>JSON.parse(s));
const el={};
for(const m of html.matchAll(/id="(\w+)"/g)){
  el[m[1]]={addEventListener(k,f){this[k]=f},getContext(){return this},
    createImageData(w,h){return {data:new Uint8ClampedArray(w*h*4)}},
    putImageData(im){this.pixels=im.data},replaceChildren(){this.rows=[]},
    insertRow(){const r={cells:[],insertCell(){const c={};this.cells.push(c);return c}};this.rows.push(r);return r}};
}
for(const k of ['previous','sun','uv','level'])el[k].value='0';
const ctx=vm.createContext({document:{getElementById:k=>el[k]},Blob,Response,DecompressionStream,atob,Math});
const script=html.split('<script>')[1].split('</script>')[0];
vm.runInContext(script,ctx);
const render=vm.runInContext('render',ctx);
const n=512*128*3;
const fmt=x=>x.toLocaleString('ru-RU');
async function run(){
  assert.equal(frames.length,n*384);
  for(const key of ['sun','uv','previous','level'])assert.equal(typeof el[key].input,'function');
  for(let scene=0;scene<16;scene++){
    const l=scene>>2,view=scene%4;
    el.sun.value=String(l);el.uv.value=String(view);
    const stats=rows.filter(r=>r.light===l&&r.view===view&&r.channel===2&&r.path!==3&&r.path!==7);
    for(let i=0;i<8;i++)for(let v=0;v<2;v++){
      el.previous.value=String(v);el.level.value=String(i);
      await render();
      const p=((8*scene+i)*3)*n;
      const a=el.left.pixels,b=el.right.pixels,d=el.difference.pixels;
      let changed=0;
      for(let x=0,y=0;x<n;x+=3,y+=4){
        let diff=false;
        for(let c=0;c<3;c++){
          const left=frames[p+v*n+x+c],right=frames[p+2*n+x+c];
          if(a[y+c]!==left||b[y+c]!==right||d[y+c]!==Math.min(255,4*Math.abs(left-right)))
            throw Error('Readback mismatch');
          if(left!==right)diff=true;
        }
        changed+=Number(diff);
      }
      assert.equal(el.status.textContent.includes(changed?fmt(changed):'совпали'),true);
      assert.equal(el.results.rows.length,6);
      for(let j=0;j<6;j++){
        const cells=el.results.rows[j].cells,counts=stats[j].stats;
        const delta=counts[2][0]-counts[v][0];
        assert.equal(cells[1].textContent,fmt(counts[v][0]));
        assert.equal(cells[2].textContent,fmt(counts[2][0]));
        assert.equal(cells[3].textContent,(delta>0?'+':'')+fmt(delta));
        assert.equal(cells[3].className,delta>0?'warn':delta<0?'ok':'');
      }
    }
  }
  el.level.value='7';const last=render();el.level.value='0';const first=render();
  await Promise.all([last,first]);
  assert.match(el.status.textContent,/совпали/);
  console.log('PASS 384 frames, 256 pairings, 1536 rows, stale request ignored');
}
run().catch(e=>{console.error(e);process.exitCode=1});

// Test the offline comparison UI with its generated private report, without a browser.
const assert=require("node:assert/strict"),fs=require("node:fs"),vm=require("node:vm");
const page=fs.readFileSync(process.argv[2],"utf8");
const doc=JSON.parse(page.split('id="data">')[1].split('</script>')[0]);
assert.equal(doc.length,8);
assert.equal(new Set(doc.map(r=>r.key)).size,8);
const source=page.split('<script>')[1].split('</script>')[0];
const ui={},options=[],grid=[];
for(const id of ['cut','key','data','frame','right','left','angle','base','label','caption','grid','full','effect'])
    ui[id]={};
ui.data.textContent=JSON.stringify(doc);
ui.key.add=o=>options.push(o);
ui.grid.replaceChildren=()=>grid.splice(0);
ui.grid.insertRow=()=>{
    const cells=[];
    grid.push(cells);
    return {insertCell(){const cell={};cells.push(cell);return cell;},get lastChild(){return cells.at(-1);}};
};
ui.left.classList={toggle(name,present){assert.equal(name,'baseline');ui.left.baseline=!!present;}};
ui.frame.style={setProperty(name,x){assert.equal(name,'--cut');ui.cutPoint=x;}};
ui.angle.value="reverse";
vm.runInNewContext(source,{Option:function(name,key){this.key=key;},location:{hash:'#'+doc[3].key},
    document:{getElementById(id){assert.ok(ui[id]);return ui[id];}}});
assert.equal(ui.key.value,doc[3].key);
assert.equal(options.length,8);
let cases=0;
for(const r of doc)for(const angle of ['reverse','high'])for(const base of [false,true]){
    ui.key.value=r.key;ui.angle.value=angle;ui.base.checked=base;
    ui.key.onchange();ui.base.onchange();ui.angle.onchange();
    assert.equal(ui.left.src,r[angle].old);
    assert.equal(ui.right.src,r[angle].new);
    assert.equal(ui.left.baseline,base);
    assert.equal(ui.full.href,'materials.html#'+r.key);
    assert.equal(grid.length,4);
    for(let i=0;i<3;i++){
        const expected=r[angle].counts.reduce((sum,c)=>sum+c[i],0);
        assert.equal(Number(grid[3][i+1].textContent.replace(/\s+/g,'')),expected);
    }
    assert.ok(ui.effect.textContent.includes(base?'y9':'комплектом'));
    for(const n of [0,50,100]){
        ui.cut.value=n;ui.cut.oninput();assert.equal(ui.cutPoint,n+'%');
    }
    cases++;
}
console.log(cases,'material, lighting and reference controls checked');

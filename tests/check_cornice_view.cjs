'use strict';
// Check the actual standalone script using a DOM stub, without a display.
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
const html=fs.readFileSync(process.argv[2],'utf8');
assert(!html.includes('@@'));
const script=html.match(/<script>([\s\S]+?)<\/script>/)[1];
const fields={};
for(const [,id] of html.matchAll(/ id="([a-z]+)"/g))fields[id]={value:0};
fields.weight.value=100;
const root={document:{getElementById(id){assert(Object.hasOwn(fields,id));return fields[id]}}};
const inspect=vm.runInNewContext(script+'\n;({data,build,update,path})',root);
assert.equal(inspect.data.profiles[1].length,241);
assert.equal(inspect.data.profiles[0].length,241);
assert(+fields.cut.value>0 && +fields.cut.value<=241);
for(const a of [-20,0,20]){
    fields.angle.value=a;fields.angle.oninput();
    fields.weight.value=100;fields.strongest.onclick();
    const values=inspect.build(1,a);
    assert(Math.max(...values)>1 && Math.max(...values)<6);
    assert.equal(+fields.cut.value,values.indexOf(Math.max(...values))+1);
    for(let i=1;i<=241;i++){
        fields.cut.value=i;
        fields.cut.oninput();
        assert(!fields.section.innerHTML.includes('NaN'));
        assert(!fields.overview.innerHTML.includes('NaN'));
        assert(Math.abs(parseFloat(fields.metric.textContent.replace(',','.'))-values[i-1])<=.00501);
    }
    fields.weight.value=0;
    fields.weight.oninput();
    assert(inspect.build(0,a).every(x=>Math.abs(x)<.001));
    for(const x of [0,500,1000]){
        fields.overview.onclick({currentTarget:{getBoundingClientRect:()=>({left:0,width:1000})},clientX:x});
        assert.equal(+fields.cut.value,x===0?1:x===500?121:241);
    }
}
console.log('Cornice viewer OK, 723 sections.');

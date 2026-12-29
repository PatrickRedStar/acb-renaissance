/* Build a self-contained offline viewer from verified, synthetic RGB dumps. */
'use strict';
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {createHash}=require('node:crypto');
const [before,after,output]=process.argv.slice(2);
if(!output)throw Error('node tools/point_view.cjs BASE_LAB NEXT_LAB NEW_PAGE');
const W=640,H=360,stride=W*H*3;
const read=(dir,name)=>JSON.parse(fs.readFileSync(path.join(dir,name),'utf8'));
const receipt=read(__dirname,'../docs/point-motion.json');
const hash=data=>createHash('sha256').update(data).digest('hex');
const sources=[before,after].map((dir,k)=>{
    const files=read(dir,'replay-inputs.json'),check=read(dir,'replay-check.json');
    assert.equal(check.schema,1);
    assert.equal(check.bytes_per_file,31*stride);
    assert.equal(files['waft_math.h'],receipt.math_headers[k]);
    for(const name of ['waft.h','waft_code.h','waft_point.c','atmos.c']){
        assert.equal(files[name],receipt.inputs[name]);
    }
    assert.equal(hash(fs.readFileSync(path.join(dir,'replay.exe'))),files['replay.exe']);
    return name=>{
        const buf=fs.readFileSync(path.join(dir,name));
        assert.equal(buf.length,31*stride);
        assert.equal(hash(buf),check.sha256[name]);
        return buf;
    };
});
function pack(buf,find){
    const frames=[],scratch=Buffer.alloc(6*W*H);
    let focus,highest=0;
    for(let frame=0;frame<31;frame++){
        let used=0;
        for(let i=0;i<stride;i+=3){
            const off=stride*frame+i;
            const r=buf[off],g=buf[off+1],b=buf[off+2];
            if(r===24&&g===39&&b===57)continue;
            scratch.writeUIntLE(i/3,used,3);
            scratch[used+3]=r;scratch[used+4]=g;scratch[used+5]=b;used+=6;
        }
        frames.push(scratch.toString('base64',0,used));
    }
    // Same outside region and channel rule as POINT. A downward pulse
    // ending at background matters too, so visit all three frame values.
    if(find)for(let t=1;t<30;t++)for(let y=0;y<H;y++)for(let x=0;x<W;x++){
        if(x>=308&&x<332&&y>=168&&y<192)continue;
        const off=stride*t+3*(y*W+x);
        for(let ch=0;ch<3;ch++){
            const a=buf[off+ch-stride],b=buf[off+ch],c=buf[off+ch+stride];
            if(Math.abs(a-c)>2)continue;
            const strength=Math.min(Math.abs(a-b),Math.abs(c-b));
            if(strength>highest){highest=strength;focus=[x,y,ch,t];}
        }
    }
    if(find){
        assert.ok(highest>=8&&focus[0]>=20&&focus[0]<W-20&&focus[1]>=5&&focus[1]<H-5);
    }
    return {frames,focus};
}
const sets={};
for(const kind of ['fire','lamp'])for(const scene of ['open','fixed','moving']){
    const k=kind+'-'+scene;
    const [a,b]=sources.map((load,i)=>pack(load(k+'.rgb'),i===0));
    sets[k]={focus:a.focus,frames:[a.frames,b.frames]};
}
const page=fs.readFileSync(path.join(__dirname,'point_view.html'),'utf8');
assert.equal(page.split('@@SETS@@').length,2);
fs.writeFileSync(output,page.replace('@@SETS@@',JSON.stringify(sets)),{flag:'wx',mode:0o600});
console.log('Packed 372 RGB frames and six pulse positions');

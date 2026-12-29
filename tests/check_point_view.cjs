/* Reconstruct every normal frame and exercise the zoom, chart and controls. */
'use strict';
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm');
const assert=require('node:assert/strict');
const [file,before,after]=process.argv.slice(2);
const html=fs.readFileSync(file,'utf8');
const els={};
for(const m of html.matchAll(/id="(\w+)"/g)){
    assert.ok(!els[m[1]]);
    els[m[1]]={style:{},setAttribute(k,value){this[k]=value;},getContext(){
        const el=this;
        return {createImageData:(w,h)=>({data:new Uint8ClampedArray(w*h*4)}),
                putImageData:img=>{el.data=img.data;}};
    }};
}
assert.ok(!html.includes('@@')&&!html.includes('http:')&&!html.includes('https:'));
const {kind,scene,gain,reset,time,prev,next}=els;
kind.value='fire';scene.value='moving';gain.value='1';
const context=vm.createContext({document:{getElementById:name=>els[name]},atob,Uint8ClampedArray});
const evaluate=s=>vm.runInContext(s,context,{timeout:3000});
evaluate(html.split('<script>')[1].split('</script>')[0]);
const W=640,H=360,N=W*H;
let verified=0;
for(const a of ['lamp','fire'])for(const b of ['open','fixed','moving']){
    kind.value=a;scene.value=b;scene.onchange();
    const [x,y,ch,t]=evaluate('[x,y,ch,step]');
    assert.ok(ch>=0&&ch<=2&&t>=1&&t<30);
    assert.ok(x<308||x>=332||y<168||y>=192);
    const files=[before,after].map(dir=>fs.readFileSync(path.join(dir,a+'-'+b+'.rgb')));
    const tap=(k,j)=>files[k][3*(N*j+W*y+x)+ch];
    assert.ok(Math.abs(tap(0,t-1)-tap(0,t+1))<=2);
    assert.ok(Math.min(Math.abs(tap(0,t)-tap(0,t-1)),Math.abs(tap(0,t)-tap(0,t+1)))>=8);
    for(const k of [0,1]){
        assert.deepEqual(Array.from(evaluate('colors['+k+']')),Array.from({length:31},(_,j)=>tap(k,j)));
    }
    for(let i=0;i<31;i++){
        time.oninput({target:{value:String(i)}});
        for(const [k,id] of ['a','b'].entries()){
            const frame=els[id].data,raw=files[k];
            for(let off=0,j=i*N*3;off<4*N;off+=4,j+=3){
                if(frame[off]!==raw[j]||frame[off+1]!==raw[j+1]||frame[off+2]!==raw[j+2]||frame[off+3]!==255)
                    assert.fail('Changed pixel '+[a,b,i,k,off]);
            }
            const cut=els['z'+id].data;
            for(let r=0;r<11;r++){
                const index=4*((y+r-5)*W+x-20);
                assert.deepEqual(cut.subarray(r*164,r*164+164),frame.subarray(index,index+164));
            }
            verified++;
        }
    }
    next.onclick();assert.equal(time.value,30);
    prev.onclick();assert.equal(time.value,29);
    gain.value='6';gain.onchange();
    for(const [k,id] of ['a','b'].entries()){
        const img=els[id].data,raw=files[k],bg=[24,39,57];
        for(let i=0;i<N;i++)for(let c=0;c<3;c++)
            if(img[4*i+c]!==Math.min(255,bg[c]+6*(raw[3*(N*29+i)+c]-bg[c])))
                assert.fail('Incorrect amplified pixel');
    }
    els.a.onclick({clientX:0,clientY:360,currentTarget:{getBoundingClientRect:()=>({width:W,height:H,left:0,top:0})}});
    assert.deepEqual(Array.from(evaluate('[x,y]')),[20,354]);
    gain.value='1';reset.onclick();assert.equal(time.value,t);
}
console.log('Verified',verified,'full RGB frames, crops, channel trajectories and review controls');

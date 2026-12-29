/* Exercise all local report states and compare unscaled pixels to readback. */
const assert=require('node:assert/strict'),vm=require('node:vm'),fs=require('node:fs'),path=require('node:path');
const [file,lab]=process.argv.slice(2);
const html=fs.readFileSync(file,'utf8');
const els={};
for(const m of html.matchAll(/id="(\w+)"/g))els[m[1]]={};
els.kind.value='fire';els.gain.value='12';
els.time.children=Array.from({length:4},()=>({setAttribute(k,x){this[k]=x;}}));
for(const name of ['a','b'])els[name].getContext=()=>({
    createImageData:(w,h)=>({data:new Uint8ClampedArray(4*w*h)}),
    putImageData:({data})=>els[name].data=data
});
const code=html.split('<script>')[1].split('</script>')[0];
vm.runInNewContext(code,{document:{getElementById:name=>els[name]}},{timeout:2000});
let checks=0;
for(const kind of ['fire','lamp'])for(const gain of [1,12]){
    els.kind.value=kind;els.kind.onchange();els.gain.value=String(gain);els.gain.onchange();
    assert.equal(els.results.innerHTML.split('<tr>').length,7);
    for(const [index,t] of ['-17','+0','+50','+100'].entries()){
        els.time.children[index].onclick();
        assert.equal(els.time.children.filter(b=>b['aria-pressed']==='true').length,1);
        assert.equal(els.time.children[index]['aria-pressed'],'true');
        for(const [id,mode] of [['a','before'],['b','after']]){
            const raw=fs.readFileSync(path.join(lab,'swap-'+kind+'-'+mode+'-'+t+'.ppm'));
            const px=raw.subarray(raw.length-640*360*3);
            const d=els[id].data;
            const bg=[24,39,57];
            for(let i=0;i<640*360;i++){
                for(let c=0;c<3;c++)assert.equal(d[i*4+c],Math.min(255,bg[c]+(px[i*3+c]-bg[c])*gain));
                assert.equal(d[i*4+3],255);
            }
            checks++;
        }
    }
}
console.log('Compared',checks,'canvases against the readback images');

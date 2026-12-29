// Check the offline report and its controls with the private fixture data.
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict');
const crypto=require('node:crypto'),zlib=require('node:zlib');
const source=fs.readFileSync(process.argv[2]);
const report=JSON.parse(fs.readFileSync(process.argv[3],'utf8'));
assert.equal(crypto.createHash('sha256').update(source).digest('hex'),report.viewer_sha256);
const body=source.toString('utf8').split('<script>')[1].split('</script>')[0];
const pos=body.indexOf('const lab='),end=body.indexOf(';\nconst el=',pos);
const lab=JSON.parse(body.slice(pos+10,end));
assert.equal(lab.scenes.length,12);
assert.equal(lab.candidate,report.candidate);
assert.equal(lab.control,report.control);
const ui={},plot={drawImage(im){this.src=im.src},
  getImageData(){
    const a=Buffer.from(this.src.split(',')[1],'base64');
    assert.equal(a.subarray(1,4).toString(),'PNG');
    assert.equal(a.readUInt32BE(16),320);assert.equal(a.readUInt32BE(20),180);
    const bytes=zlib.inflateSync(a.subarray(41,41+a.readUInt32BE(33)));
    assert.equal(bytes.length,180*961);
    const data=new Uint8ClampedArray(320*180*4);
    for(let i=0;i<320*180;i++){
      const p=1+3*i+Math.floor(i/320);
      data[4*i]=bytes[p];data[4*i+1]=bytes[p+1];data[4*i+2]=bytes[p+2];data[4*i+3]=255;
    }
    return {data};
  },
  putImageData(img){this.view=img.data}
};
const document={createElement(){return {}},getElementById(id){
  return ui[id]??=( {value:0,hidden:id==='difference',classList:{toggle(){}},appendChild(){},setAttribute(){},
    stepUp(){this.value++},stepDown(){this.value--},getContext(){return plot},decode(){return Promise.resolve()}} );
}};
vm.runInNewContext(body.slice(0,pos)+body.slice(end+1),{document,lab});
(async()=>{
  for(const [index,s] of lab.scenes.entries()){
    ui.scene.value=index;ui.scene.onchange();
    const group=Object.values(report.groups)[Math.floor(index/4)].paths[[3,1,0,2][index%4]];
    assert.equal(s.frames.length,16);
    assert.deepEqual([s.before,s.after,s.delta],[group.before.returns8,group.after.returns8,group.delta]);
    assert(ui.prev.disabled);
    ui.next.onclick();assert.equal(ui.frame.value,1);
    ui.prev.onclick();assert.equal(ui.frame.value,0);
    ui.showA.onclick();assert(ui.b.hidden&&!ui.a.hidden);
    ui.showB.onclick();assert(ui.a.hidden&&!ui.b.hidden);
    ui.diff.onclick();assert(!ui.difference.hidden);
    plot.view=null;
    for(let i=0;i<16;i++){
      ui.frame.value=i;ui.frame.oninput();
      assert.equal(ui.old.src,s.frames[i][0]);
      assert.equal(ui.new.src,s.frames[i][1]);
    }
    await new Promise(resolve=>setImmediate(resolve));
    assert(plot.view && plot.view.some((v,i)=>i%4===0&&v>0));
    assert(ui.next.disabled);
    ui.pair.onclick();assert(!ui.a.hidden&&!ui.b.hidden&&ui.difference.hidden);
  }
  console.log('PASS 12 views, synchronized controls, signed difference, embedded PNG check');
})().catch(err=>{console.error(err);process.exitCode=1});

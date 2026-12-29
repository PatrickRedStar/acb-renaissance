/* Offline D3D9 coverage comparison. Only aggregated metrics belong in Git. */
'use strict';
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto'),assert=require('node:assert/strict');
const [before,after,summary,view]=process.argv.slice(2);
if(!view)throw Error('node tools/meadow_view.cjs <old sweep> <new sweep> <new metrics.json> <new local.html>');
const root=path.dirname(__dirname);
const sets=[before,after],kinds=['flower','herb','stone'],names=['Цветок','Розетка','Камень'];
const file=(dir,name)=>fs.readFileSync(path.join(dir,name));
const sha=buf=>crypto.createHash('sha256').update(buf).digest('hex');
const current=sha(file(root,'next/dressing/dressing.h'));
const fixtures=sha(file(root,'tests/dressing_gpu.c'));
const old='72911fac2d15bf603930586fb495e93a52d7cf58e4c35fed34f7a7c96c152a98';
assert.notEqual(current,old);
const data={previous:old,current,fixture:fixtures,frames_each:1950,measurements:{},summary:{}};
const ui={names,masks:[],curves:[]};
for(const [i,dir] of sets.entries()){
    const manifest=file(dir,'inputs.sha256').toString('ascii').trim().split(/\r?\n/);
    const files=['src/next/dressing/dressing.h','src/tests/dressing_gpu.c','6ee815b7.vs'];
    for(const [j,key] of files.entries()){
        const digest=sha(file(dir,key));
        assert.equal(manifest[j],digest+'  '+key);
        assert.equal(digest,[i?current:old,fixtures,'d3f68aeab691fc15aec2cf0f4655c77bb337f8e85d56171bb98746481efa9522'][j]);
    }
    const result=file(dir,'dressing-test.txt').toString('ascii').trim().split(/\r?\n/);
    assert(result.at(-1)==='PASS');
    const series={},masks={};
    for(const name of ['fade','distance']){
        const rows=file(dir,'dressing-'+name+'.csv').toString('ascii').trim().split(/\r?\n/);
        const headers=(name==='distance'?'axis,':'')+'shape,detail_pct,step,meters,fade,visible,gained,lost,top,pulses';
        assert.equal(rows.shift(),headers);
        assert.equal(rows.length,name==='distance'?1560:390);
        for(const row of rows){
            const cols=row.split(',');
            const axis=name==='fade'?0:Number(cols.shift());
            assert(name==='fade' || [1,2,3,4].includes(axis));
            const k=kinds.indexOf(cols.shift());
            assert(k>=0 && cols.length===9);
            const [lod,step,meters,fade,px,plus,minus,top,pulse]=cols.map(Number);
            const id=[k,axis,lod].join('-');
            const points=series[id]??=[];
            assert([40,100].includes(lod) && step===points.length && step<=64);
            assert.equal(meters,4+step/16);
            assert([px,plus,minus,top,pulse].every(n=>Number.isSafeInteger(n)&&n>=0&&n<=640*640));
            assert(fade>=0 && fade<=1 && (px?top>0 && top<=560:top===640));
            assert(step || (px && !fade && !plus && !minus));
            if(step){
                const prev=points.at(-1);
                assert(fade>=prev[2] && px+minus===prev[0]+plus);
                assert(pulse<=plus+minus && pulse<=prev[3]);
            }
            if(step<2)assert.equal(pulse,0);
            if(fade===1)assert.equal(px,0);
            if(step===64)assert.equal(fade,1);
            points.push([px,pulse,fade,plus+minus]);
        }
    }
    assert.equal(Object.keys(series).length,30);
    for(const [key,pts] of Object.entries(series)){
        assert.equal(pts.length,65);
        const entry=data.measurements[key]??=[];
        entry.push({near:pts[0][0],peak_area_step:Math.max(...pts.slice(1).map((p,j)=>Math.abs(p[0]-pts[j][0]))),
                    peak_changed:Math.max(...pts.map(p=>p[3])),pulses:pts.reduce((a,p)=>a+p[1],0),
                    peak_pulses:Math.max(...pts.map(p=>p[1])),first_empty:pts.findIndex(p=>!p[0])});
    }
    for(const [k,kind] of kinds.entries()){
        for(const dist of ['near','half']){
            const p=file(dir,kind+'-'+dist+'.ppm'),header=Buffer.from('P6\n640 640\n255\n');
            assert(p.subarray(0,header.length).equals(header) && p.length===header.length+640*640*3);
            // Exact horizontal runs, no fitted outline or resampling.
            let count=0,gap=0,blank=0;
            const runs=[];
            for(let y=0;y<640;y++){
                const start=count;
                let x0=-1;
                for(let x=0;x<=640;x++){
                    const pos=header.length+(y*640+x)*3;
                    const v=x===640?0:p[pos];
                    if(x!==640)assert((v===255||v===0) && v===p[pos+1] && v===p[pos+2]);
                    if(v){if(x0<0)x0=x;count++;}
                    else if(x0>=0){runs.push(y,x0,x-x0);x0=-1;}
                }
                if(count>start){gap=Math.max(gap,blank);blank=0;}
                else if(count)blank++;
            }
            const points=series[k+'-0-100'];
            assert.equal(count,points[dist==='near'?0:32][0]);
            (data.summary[kind]??={})[dist+'_'+i]={pixels:count,largest_internal_gap:gap};
            masks[k+'-'+dist]=runs;
        }
    }
    ui.curves.push(series);
    ui.masks.push(masks);
}
for(const [id,ms] of Object.entries(data.measurements)){
    if(id.startsWith('2-'))assert.deepEqual(ui.curves[0][id],ui.curves[1][id]);
    for(let n=0;n<65;n++)assert.equal(ui.curves[0][id][n][2],ui.curves[1][id][n][2]);
}
for(const [group,axes] of Object.entries({fixed:[0],tuning:[1,2],validation:[3,4]})){
    data.summary[group]=[0,1].map(i=>kinds.map((_,k)=>axes.reduce((a,v)=>a+[40,100].reduce((b,l)=>
        b+data.measurements[[k,v,l].join('-')][i].pulses,0),0)));
}
const html=file(__dirname,'meadow_view.html').toString('utf8');
assert.equal(html.split('@@DATA@@').length,2);
fs.writeFileSync(summary,JSON.stringify(data,null,2)+'\n',{flag:'wx'});
fs.writeFileSync(view,html.replace('@@DATA@@',JSON.stringify(ui)),{flag:'wx'});
console.log(data.summary);

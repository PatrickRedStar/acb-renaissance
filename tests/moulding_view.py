"""Generate native geometry evidence and a local-only sectional viewer."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
HERE=ROOT/'tests'
sha=lambda p: hashlib.sha256(p.read_bytes()).hexdigest()


def measure(hd,work):
    flags=['clang','-std=c11','-ffp-contract=off','-Wall','-Wextra','-Werror','-Wno-unused-function']
    args=[HERE/'moulding.c','-lm','-o',work/'mould']
    for options in (['-O1','-fsanitize=address,undefined','-fno-sanitize-recover=all'],['-O2']):
        subprocess.run(flags+options+args,check=True)
        p=subprocess.check_output([work/'mould',hd,work/'sections.csv'])
        current=json.loads(p)
        with (work/'sections.csv').open('rb') as f:
            current['sections_sha256']=hashlib.file_digest(f,'sha256').hexdigest()
        if options[0]=='-O1':
            safe=current.copy()
            del safe['median_cpu_ms_21']
        else:
            assert safe=={k:v for k,v in current.items() if k!='median_cpu_ms_21'}
    current.update(height=sha(hd/'w_9f798707.tex'),mesh=sha(ROOT/'next/surfaces/stone_mesh.h'),
                   profile=sha(ROOT/'next/surfaces/stone_moulding.h'),fixture=sha(HERE/'moulding.c'))
    (work/'native.json').write_text(json.dumps(current,indent=2,allow_nan=False)+'\n')
    print(current['changed_L8'],current['median_cpu_ms_21'])


def projection(grid,name):
    """Orthographic profile occlusion in object space, not game pixels.

    At fixed projected position and positive angle the largest along-section
    coordinate is nearest the eye. Sweep from that end. Only a new running
    minimum of the projection can expose a segment to the viewer.
    """
    import numpy as np
    if name=='stone':
        lines=grid[21:44,:,:]
        x=lines[:,:,5]
    else:
        rows=slice(23,36) if name=='top' else slice(18,35)
        lines=grid[rows,135:399,:].transpose(1,0,2)
        x=lines[:,:,6]
    dx=np.diff(x,axis=1)
    assert (dx>0).all()
    def hidden(h,angle):
        if angle<0:
            return measure(-x[:,::-1],h[:,::-1],-angle)
        return measure(x,h,angle)
    def measure(u,h,angle):
        a=np.radians(angle)
        screen=u*np.cos(a)-h*np.sin(a)
        front=np.minimum.accumulate(screen[:,::-1],axis=1)[:,::-1]
        total=np.diff(screen,axis=1)
        visible=np.divide(np.diff(front,axis=1),total,out=np.zeros_like(total),where=total>0)
        assert np.min(visible)>=0 and np.max(visible)<=1.000001
        step=np.diff(u,axis=1)
        return float(np.mean(np.sum((1-visible)*step,axis=1)))
    output=dict(sections=len(lines),span_mm=round(float(np.mean(x[:,-1]-x[:,0])),3))
    for label,z in [('before',7),('after',8)]:
        h=lines[:,:,z]
        assert hidden(h,0)==0
        tests={str(a):round(hidden(h,a),4) for a in (-80,-70,-60,0,60,70,80)}
        t=np.clip((10-np.linspace(5,10,101))/5,0,1)
        gain=t*t*(3-2*t)
        assert tuple(gain[[0,50,100]])==(1.,.5,0.) and np.all(np.diff(gain)<=0)
        peak=float(np.max(h))
        output[label]=dict(mean_hidden_mm=tests,peak_mm=round(peak,4),
                           max_step_5cm_mm=round(float(np.max(-np.diff(gain))*peak),4),
                           steepest_deg=round(float(np.degrees(np.arctan(np.max(abs(np.diff(h,axis=1)/dx))))),3))
    return output


def viewer(hd,work,bundle,bench,dest):
    import base64
    import numpy as np
    sys.path.insert(0,str(ROOT/'tools'))
    from check_material_pack import HEADER,layout,decode,FORMATS
    if (dest.suffix!='.html' or dest.is_symlink() or dest.resolve().is_relative_to(ROOT)
            or any((p/f).exists() for p in dest.resolve().parents
                   for f in ('.git','ACBSP.exe','ACRSP.exe'))):
        raise ValueError('Choose a local gallery outside the checkout and game')
    read=lambda p: json.loads(p.read_text())
    result=read(work/'native.json')
    assert result['sections_sha256']==sha(work/'sections.csv')
    assert result['height']==sha(hd/'w_9f798707.tex') and result['fixture']==sha(HERE/'moulding.c')
    assert result['profile']==sha(ROOT/'next/surfaces/stone_moulding.h')
    assert result['mesh']==sha(ROOT/'next/surfaces/stone_mesh.h')
    suite=read(bench)
    assert suite['candidate']==sha(bundle/'dist/gfx_roma01.dll')==sha(ROOT/'dist/gfx_roma01.dll')
    material=bundle/'gfx_r01/9f798707.tex'
    template=ROOT/'tools/moulding_view.html'
    gpu=suite['fixtures']['trim2']['moulding']
    result.update(candidate=suite['candidate'],colour=sha(material),normal=sha(bundle/'gfx_r01/d8486d16.tex'),
                  shader_calls=sha(ROOT/'docs/trim-calls.json'),depth=gpu,template=sha(template),
                  viewer_code=sha(Path(__file__)),city_verified=False)
    with material.open('rb') as f:
        fmt,levels=layout(f.read(HEADER.size))
        assert fmt=='DXT1'
        for w,h,n in levels:
            if w==h==1024:
                rgb=decode(f.read(n),w,h,FORMATS[fmt][1])[:,:,:3]
                break
            f.seek(n,1)
        else: raise ValueError('Missing mip')
    raw=np.loadtxt(work/'sections.csv',delimiter=',').reshape(4,57,533,9)
    assert np.isfinite(raw).all()
    encode=lambda a: base64.b64encode(a.tobytes()).decode('ascii')
    panels=[]
    result['projection']={}
    for (name,t),grid in zip(gpu.items(),raw[1:],strict=True):
        assert np.all(grid[:,:,0]==t['offset']) and t['after']==t['repeat']!=t['before']
        assert (grid[:,:,1]==np.arange(533)).all() and (grid[:,:,2]==np.arange(57)[:,None]).all()
        assert np.all(np.diff(grid[:,:,5],axis=1)>0) and np.all(np.diff(grid[:,:,6],axis=0)>0)
        panels.append(dict(key=name,grid=encode(grid[:,:,3:].astype('<f4')),**t))
        result['projection'][name]=projection(grid,name)
    middle=raw[2,32]
    assert abs(middle[0,4]-160)<.01
    x=middle[:,3]-.5
    seams=[0,54,109,161,196,232,255]
    def summary(a):
        return [round(float(z),3) for z in np.median(a[:,7:9],axis=0)]
    faces=[summary(middle[(x>l+5)&(x<r-5)]) for l,r in zip(seams,seams[1:])]
    cuts=[summary(middle[abs(x-c)<.75]) for c in seams[1:-1]]
    assert all(3<new<=12 and new>old+2 for old,new in faces)
    assert all(abs(new-old)<.0001 for old,new in cuts)
    result.update(median_faces_mm=faces,median_joints_mm=cuts)
    payload=dict(rgb=encode(rgb),panels=panels,module=suite['candidate'][:12])
    page=template.read_text().replace('@@DATA@@',json.dumps(payload,separators=(',',':')))
    assert '@@' not in page and 'https:' not in page and 'http:' not in page
    tmp=work/'preview.html'
    tmp.write_text(page)
    subprocess.run(['node',HERE/'check_moulding.cjs',tmp],check=True,timeout=40)
    with dest.open('x') as out:
        out.write(page)
    result.update(viewer=sha(dest))
    (work/'moulding-01.json').write_text(json.dumps(result,indent=2,allow_nan=False)+'\n')
    print(faces,cuts)


if __name__=='__main__':
    hd,work=map(lambda p:Path(p).resolve(strict=True),sys.argv[1:3])
    if work.is_relative_to(ROOT) or (work/'ACBSP.exe').exists():
        raise ValueError('Expected a private work directory')
    if len(sys.argv)==3:
        measure(hd,work)
    elif len(sys.argv)==6:
        viewer(hd,work,*map(Path,sys.argv[3:]))
    else:
        sys.exit('Expected HD folder, work directory and optionally bundle, suite and viewer destination')

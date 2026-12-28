"""Summarize sampled render submissions from gfx_log.txt. No probes or uploads."""
import argparse, json, re
from pathlib import Path
KEYS={'fc1f7b74':'Roof_Tiles','0ee03349':'OldStone','8cf6cf8c':'BaseStone','4ca101b6':'Broken_Marble',
      'a9ad9535':'Roof_Elements','f1349b86':'Door_01A','9f798707':'Trim_02A',
      '8e294ee9':'Trim_01A','0567e7f1':'Door_02A','b1ac1478':'TrimRich_01A',
      '3d35fdda':'TrimsCastel_01A','56fe7441':'WoodDoor_01A','8737c7d1':'R_Door_01A',
      '99ec77c0':'A_Trim_01A','0c66edee':'R_Deco_01A','5df42f6c':'TrimFronton_01',
      'c28cbda0':'RMA_A_Trim_02A','2b8ea71f':'R_Marble_01A','97e85d8b':'EmbossStone_01A'}
# swMat[] order in stone_budget.h. The decimal profile is a zero-based
# index. The final field independently identifies its eight-digit colour key.
PROFILE_KEYS=tuple(KEYS)
HEIGHT_FAILURES=(None,'desc_or_null','format_or_pool','size','lock','pitch_or_pointer','unlock')
COUNT=('frame','seen','gate','state','vs','source','budget','far','invalid','full','pending','drawn')
DETAIL={0:'pixel_shader_and_layers',1:'depth_func_and_states',2:'vs_size_and_hash',
        4:'stream0_pool_usage',5:'stream1_pool_usage',6:'index_pool_usage',
        7:'cornice_partial_buffers',8:'cornice_cull_mode',
        16:'stencil_refused',17:'stencil_accepted',18:'deformation',19:'camera_origin',
        20:'camera_depth',21:'world_scale',22:'layer_blend',23:'layer_hidden',24:'height_softened'}
def fresh():
    return dict(module=None,mode=None,materials={},effects={},errors=[],bad_rows=0)
PAVE_GATES=('original_shader','depth_or_alpha','wide_variant','shader_warmup',
            'height_map','sampler_bind','shader_bind','draw_error')
POST_FAILURES=('bind_scene','bind_depth','bind_resolved_texture','depth_transfer',
               'reset_point_size','bind_ambient','unbind_depth','copy_color',
               'particle_setup','particle_constants','particle_draw','particle_cleanup','restore_state')
def paving(out,values):
    # Shader creation and failures have no family ID. One shader is shared.
    kind,=[k for k in ('candidate','built','draw','failed','skip') if k in values]
    if kind=='failed':
        reason=values[kind]
        if reason not in ('shader','restore'):raise ValueError()
        out.setdefault('paving',{}).setdefault('failures',[]).append(reason)
        return
    frame=int(values['frame'])
    number=int(values[kind])
    if frame<0 or number<=0:raise ValueError()
    if kind=='built':
        out.setdefault('paving',{}).setdefault('built',dict(frame=frame,words=number))
        return
    # rp.seen[4] and rp.shown[4] reserve zero for unsupported materials.
    if number>3:raise ValueError()
    sample=dict(frame=frame)
    if kind=='candidate':
        for field in ('ps','wide'):
            if not re.fullmatch(r'[0-9a-fA-F]{1,8}',values[field]):raise ValueError()
            sample[field]=values[field].lower().zfill(8)
    elif kind=='skip':
        gate=int(values['gate'])
        if not 0<=gate<len(PAVE_GATES):raise ValueError()
    else:
        sample['faces']=int(values['faces'])
        if sample['faces']<=0:raise ValueError()
    families=out.setdefault('paving',{}).setdefault('families',{})
    family=families.setdefault(str(number),dict(submitted=False))
    if kind=='skip':
        family.setdefault('first_skip',{}).setdefault(PAVE_GATES[gate],frame)
    elif kind=='candidate':
        family.setdefault('candidate',sample)
    else:
        family.setdefault('first_draw',sample)
        family['submitted']=True
def height_failure(out,parts,values):
    # Reject duplicate fields, extra tokens and damaged keyed records before
    # mutating the report. An omitted key alone is not proof of a legacy error.
    expected={'code','frame','a','b'}
    if 'key' in values:expected.add('key')
    if set(values)!=expected or len(parts)!=1+len(expected) or values['code']!='14':
        raise ValueError()
    if any(not re.fullmatch(r'0|[1-9][0-9]{0,9}',values[k]) for k in ('frame','a','b')):
        raise ValueError()
    frame,profile,reason=(int(values[k]) for k in ('frame','a','b'))
    if frame>0x7fffffff:raise ValueError()
    if 'key' not in values:
        # Legacy swLog(14,0,0) disabled the entire layer.
        if profile or reason:raise ValueError()
        out['errors'].append(14)
        return
    key=values['key'].lower()
    if (not re.fullmatch(r'[0-9a-f]{8}',key) or profile>=len(PROFILE_KEYS)
            or PROFILE_KEYS[profile]!=key or not 1<=reason<len(HEIGHT_FAILURES)):
        raise ValueError()
    sample=dict(profile=profile,material=KEYS[key],frame=frame,reason_code=reason,
                reason=HEIGHT_FAILURES[reason])
    out.setdefault('height_failures',{}).setdefault(key,sample)

def dressing(out,parts,values):
    """Bound the contents of recorded submissions for the five and fourteen strip layout."""
    if len(parts)!=4 or set(values)!={'draw','frame','triangles'}:raise ValueError()
    row={k:int(values[k]) for k in ('draw','frame','triangles')}
    draw,frame,faces=row.values()
    if draw<1 or frame<0 or faces<1:raise ValueError()
    if (out['module'] or '').lower()=='gfx_roma01.dll':
        # 210 faces fit either 14 stones or 5 plants. Keep every solution.
        options=[dict(stones=s,plants=p) for s in range(17) for p in range(17-s)
                 if 15*s+42*p==faces]
        if not options:raise ValueError()
        evidence=out.setdefault('dressing',dict(samples=0,ambiguous=0,confirmed=0))
        if evidence['samples'] and draw<=evidence['latest']['draw']:raise ValueError()
        evidence['samples']+=1
        evidence['ambiguous']+=int(len(options)>1)
        evidence['latest']=dict(**row,possibilities=options)
        if options[0]['stones']>0:
            evidence['confirmed']+=1
            evidence.setdefault('first_stone_draw',evidence['latest'])
    out['effects']['DRESS']=row

MESH_FLAGS=('vertex_shader','morph','declaration','mesh_budget','stream0',
            'stream1','index_buffer','uv_scale','blend_constants')

def ground_sample(mesh,buffers):
    """Parse only adjacent lines from one observation. Never infer index contents."""
    def fields(parts,keys):
        data=dict(item.split('=',1) for item in parts[1:])
        if set(data)!=set(keys.split()) or len(parts)!=len(data)+1:raise ValueError()
        return data
    def nums(text,pattern):
        raw=text.split(',')
        if len(raw)!=len(pattern):raise ValueError()
        result=[]
        for token,kind in zip(raw,pattern):
            regex={'x':r'[0-9A-Fa-f]{1,8}','d':r'[0-9]{1,10}','s':r'-?[0-9]{1,9}'}[kind]
            if not re.fullmatch(regex,token):raise ValueError()
            n=int(token,16 if kind=='x' else 10)
            if n>0xffffffff:raise ValueError()
            result.append(n)
        return result
    m=fields(mesh,'family frame nv faces vs bytes b15 fail decl uv mix')
    b=fields(buffers,'family frame v0 v1 ib span full')
    family,frame,nv,faces,size,vs,morph,fail=[nums(m[key],kind)[0] for key,kind in
        zip('family frame nv faces bytes vs b15 fail'.split(),'dddddxsx')]
    if (m['family']!=b['family'] or m['frame']!=b['frame'] or family not in (1,2,3) or
            morph not in (-1,0,1) or fail>=512):raise ValueError()
    span,full=(nums(b[k],'x')[0] for k in ('span','full'))
    if span>7 or full&~span:raise ValueError()
    decl=nums(m['decl'],'xxxxxx')
    if not fail and (vs!=0xeccbb5a1 or size!=1832 or morph or not 3<=nv<=2048 or
                     not 1<=faces<=768 or span&5!=5 or not all(decl)):raise ValueError()
    row=dict(family=family,frame=frame,vertices=nv,faces=faces,vs=f'{vs:08x}',bytes=size,
             morph=morph,flags=fail,issues=[k for i,k in enumerate(MESH_FLAGS) if fail&(1<<i)],
             span=span,full=full,layout={},buffers={})
    for key,value in zip(('position','normal','tangent','uv0','ao4','color'),decl):
        row['layout'][key]=dict(stream=value>>16,type=value>>8&255,offset=value&255) if value else None
    for key in ('v0','v1','ib'):
        seq=nums(b[key],'dxxxx' if key=='ib' else 'dxxxxdx')
        row['buffers'][key]=dict(zip(('bytes','format','type','usage','pool','stride','frequency'),seq))
    for key,pattern in (('uv','ss'),('mix','ssss')):
        row[key]=[None if v==-99999999 else v/10000 for v in nums(m[key],pattern)]
    return row

def report(lines):
    out=fresh()
    pending=None
    for line in lines:
        prev,pending=pending,None
        if len(line)>2048:continue
        mod=re.search(r'(?:модуль|module)\s+(gfx_[a-z0-9]+\.dll)\s*:',line,re.I)
        if mod:
            out=fresh()
            out['module']=mod[1]
        parts=line.strip().split()
        if parts and parts[0] in ('PAVEMESH','PAVEBUF'):
            if not line.endswith('\n'):continue
            if parts[0]=='PAVEMESH':
                pending=parts
            else:
                try:
                    if not prev:raise ValueError()
                    row=ground_sample(prev,parts)
                    ground=out.setdefault('paving_mesh',dict(records=0,matched=0,last=[]))
                    ground['records']+=1
                    ground['matched']+=int(row['flags']==0)
                    ground['last']=(ground['last']+[row])[-9:]
                except (ValueError,KeyError):
                    out['bad_rows']+=1
            continue
        if not parts or parts[0] not in ('STONE','CLAY','MOULD','RELIEF','ATMOS','DRESS','PAVE','POOL','FILM','WAFT','POST'):continue
        if not line.endswith('\n'):continue # a live writer may be halfway through
        try:
            values=dict(x.split('=',1) for x in parts[1:] if '=' in x)
            if parts[0] in ('CLAY','MOULD'):
                field=parts[0].lower()
                target='fc1f7b74' if field=='clay' else '9f798707'
                if len(parts)!=4 or len(values)!=3:raise ValueError()
                frame=int(values['frame'])
                if frame<0:raise ValueError()
                if 'fit' in values:
                    if values['fit'] not in ('0','1') or values['key'].lower()!=target:raise ValueError()
                    out[field]=dict(fit=int(values['fit']),fit_frame=frame)
                else:
                    n=int(values['vertices'])
                    if values['draw'].lower()!=target or not 3<=n<=34300:raise ValueError()
                    state=out.get(field,{})
                    if state and (not state['fit'] or state['fit_frame']>frame):raise ValueError()
                    out.setdefault(field,dict(fit=None)).update(draw_frame=frame,vertices=n)
            elif parts[0]=='STONE':
                if sum(x.startswith('code=') for x in parts)>1:raise ValueError()
                code=int(values.get('code','-1'))
                if code==14:
                    height_failure(out,parts,values)
                    continue
                if code==0:
                    out['mode']=int(values['a'])
                if code in (15,16):
                    sample={k:int(values[k]) for k in ('frame','a','b')}
                    if not 0<sample['a']<=sample['b']:raise ValueError()
                    state='built' if code==15 else 'submitted'
                    out.setdefault('roof_edges',{})[state]=dict(frame=sample['frame'],
                           raised_samples=sample['a'],mesh_vertices=sample['b'])
                if code in (11,12,13):out['errors'].append(code)
                if code in (18,19,20,21):
                    frame,protruding,vertices=(int(values[k]) for k in ('frame','a','b'))
                    if not 0<protruding<=vertices or frame<0:raise ValueError()
                    state='built' if code in (18,20) else 'submitted'
                    name='cornice_lip' if code>=20 else 'overhang'
                    out.setdefault(name,{})[state]=dict(frame=frame,
                        full_weight_vertices=protruding,mesh_vertices=vertices)
                if code==17:
                    c=int(values['a'])
                    if c not in (0,1):raise ValueError()
                    out.setdefault('slope_fallback',[]).append('color' if c else 'plain')
            elif parts[0]=='RELIEF':
                if 'pace' in values:
                    key=f"{int(values['pace'],16):08x}"
                    sample={k:int(values[k]) for k in ('frame','warm','admitted','submitted','half','strong','peak')}
                    hit,half,high,peak=(sample[k] for k in ('submitted','half','strong','peak'))
                    if (key not in KEYS or min(sample.values())<0 or peak>1000
                            or not high<=half<=hit<=sample['admitted']
                            or (not hit and peak) or bool(high)!=(peak>=900) or bool(half)!=(peak>=500)):
                        raise ValueError()
                    out.setdefault('material_frames',{})[key]=dict(material=KEYS[key],**sample)
                    if hit:
                        m=out['materials'].setdefault(key,dict(material=KEYS[key],submitted=False,details={}))
                        m['submitted']=True
                    continue
                if 'slope' in values:
                    key=f"{int(values['slope'],16):08x}"
                    sample={k:int(values[k]) for k in ('frame','tilted','vertices')}
                    if key not in KEYS or sample['frame']<0 or not 0<sample['tilted']<=sample['vertices']<=34300:
                        raise ValueError()
                    out.setdefault('slope_draws',{}).setdefault(key,dict(material=KEYS[key],**sample))
                    continue
                if 'priority' in values:
                    key=f"{int(values['priority'],16):08x}"
                    sample={k:int(values[k]) for k in ('frame','scans','promoted')}
                    if key not in KEYS or sample['frame']<0 or not 0<sample['promoted']<=sample['scans']:
                        raise ValueError()
                    out['priority_sample']=dict(material=KEYS[key],**sample)
                    continue
                kind=next((x for x in ('draw','count','detail','candidate') if x in values),None)
                if not kind:continue
                key=f"{int(values[kind],16):08x}"
                if key not in KEYS:continue
                m=out['materials'].setdefault(key,dict(material=KEYS[key],submitted=False,details={}))
                if kind=='draw':
                    m['first_mesh']={k:int(values[k]) for k in ('faces','out','color')}
                    m['submitted']=True
                elif kind=='count':
                    sample={k:int(values[k]) for k in COUNT}
                    if min(sample.values())<0 or sample['drawn']>sample['seen']:raise ValueError()
                    m['last_sample']=sample
                    m['submitted'] |= sample['drawn']>0
                elif kind=='detail':
                    field=DETAIL.get(int(values['code']))
                    if field:m['details'][field]=[f"{int(values[k],16):08x}" for k in ('a','b')]
            elif parts[0]=='POST':
                step,frame=int(values['failed']),int(values['frame'])
                if not 1<=step<=len(POST_FAILURES) or frame<0:raise ValueError()
                out.setdefault('post_failures',{}).setdefault(POST_FAILURES[step-1],frame)
            elif parts[0]=='WAFT':
                source=int(values['source'])
                sample={k:int(values[k]) for k in ('frame','embers','triangles')}
                hot,n=sample['embers'],sample['triangles']
                if (source not in (0,1) or sample['frame']<0 or n%2 or not 2<=n<=74
                        or not 0<=hot<=min(n//2,10) or (hot>0)!=bool(source)):
                    raise ValueError()
                out.setdefault('light_sources',{}).setdefault(('lamp','fire')[source],sample)
            elif parts[0]=='FILM':
                frame,pos=int(values['frame']),int(values['input'])
                if (frame<0 or pos not in (1,2,3) or len(parts)!=1+len(values)
                        or not line.endswith('\n')):raise ValueError()
                row=dict(frame=frame,input=pos)
                if set(values)=={'failed','frame','input'} and values['failed']=='1':
                    out.setdefault('film_failed',{}).setdefault(str(pos),row)
                elif set(values)=={'draw','frame','input','faces'} and values['draw']=='1' and int(values['faces'])>0:
                    out['effects'].setdefault('FILM',dict(row,draw=1,triangles=int(values['faces'])))
                else:raise ValueError()
            elif parts[0]=='POOL':
                frame,faces=int(values['frame']),int(values['faces'])
                if values['draw']!='1' or faces<1 or frame<0:raise ValueError()
                out['effects'].setdefault('POOL',dict(draw=1,frame=frame,triangles=faces))
            elif parts[0]=='PAVE':
                paving(out,values)
            elif parts[0]=='DRESS':
                dressing(out,parts,values)
            elif 'draw' in values:
                out['effects'][parts[0]]={k:int(values[k]) for k in ('draw','frame','triangles')}
        except (ValueError,KeyError):
            out['bad_rows']+=1
    out['missing_evidence']=[name for k,name in KEYS.items()
                             if not out['materials'].get(k,{}).get('submitted')]
    out['note']='Latest module only. Cumulative samples, not totals. A draw submission does not establish visibility or good frame pacing.'
    return out
if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('log',type=Path)
    a=cli.parse_args()
    with a.log.open(encoding='utf-8',errors='replace') as f:
        print(json.dumps(report(f),indent=2))

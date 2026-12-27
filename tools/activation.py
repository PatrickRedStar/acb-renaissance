"""Summarize sampled render submissions from gfx_log.txt. No probes or uploads."""
import argparse, json, re
from pathlib import Path
KEYS={'fc1f7b74':'Roof_Tiles','0ee03349':'OldStone','8cf6cf8c':'BaseStone','4ca101b6':'Broken_Marble',
      'a9ad9535':'Roof_Elements'}
COUNT=('frame','seen','gate','state','vs','source','budget','far','invalid','full','pending','drawn')
DETAIL={0:'pixel_shader_and_layers',1:'depth_func_and_states',2:'vs_size_and_hash',
        4:'stream0_pool_usage',5:'stream1_pool_usage',6:'index_pool_usage'}
def fresh():
    return dict(module=None,mode=None,materials={},effects={},errors=[],bad_rows=0)
def report(lines):
    out=fresh()
    for line in lines:
        if len(line)>2048:continue
        mod=re.search(r'(?:модуль|module)\s+(gfx_[a-z0-9]+\.dll)\s*:',line,re.I)
        if mod:
            out=fresh()
            out['module']=mod[1]
        parts=line.strip().split()
        if not parts or parts[0] not in ('STONE','RELIEF','ATMOS','DRESS'):continue
        if not line.endswith('\n'):continue # a live writer may be halfway through
        try:
            values=dict(x.split('=',1) for x in parts[1:] if '=' in x)
            if parts[0]=='STONE':
                code=int(values.get('code','-1'))
                if code==0:
                    out['mode']=int(values['a'])
                if code in (15,16):
                    sample={k:int(values[k]) for k in ('frame','a','b')}
                    if not 0<sample['a']<=sample['b']:raise ValueError()
                    state='built' if code==15 else 'submitted'
                    out.setdefault('roof_edges',{})[state]=dict(frame=sample['frame'],
                           raised_samples=sample['a'],mesh_vertices=sample['b'])
                if code in (11,12,13,14):out['errors'].append(code)
            elif parts[0]=='RELIEF':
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

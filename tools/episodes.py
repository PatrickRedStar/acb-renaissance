#!/usr/bin/env python3
"""Read one archived Blink episode. Never capture, modify files or submit probes."""
import argparse
from collections import Counter
import gzip
import json
import math
from pathlib import Path
import re
import sys
import time
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'diagnostics'/'d3d9'))
from analyze import sampled_slots
READ_ERRORS=(ValueError,TypeError,KeyError,AttributeError,OSError,EOFError,OverflowError,RecursionError)

def require(ok,why):
    if not ok: raise ValueError(why)

def read_local(path,limit):
    require(path.is_file() and not path.is_symlink(),'Expected a regular local file')
    with (gzip.open if path.suffix=='.gz' else open)(path,'rb') as f:
        data=f.read(limit+1)
    require(len(data)<=limit,'Episode too large for lightweight analysis')
    return json.loads(data)

def validate(meta,s):
    if s['incomplete'] or s['warnings'] or s['missing_frames'] or s['missing_draws'] or s['missing_materials']:
        raise ValueError(f"Partial draw archive. Missing frames={s['missing_frames']} "
                         f"draws={s['missing_draws']} materials={len(s['missing_materials'])}")
    require(meta['frame']==s['frame'] and len(s['frames'])>=3,'Wrong anchor or too few frames')
    frames={}
    prev=None
    for f in s['frames']:
        n=f['frame']
        require(f['id']==s['id'] and not f['thread_skips'] and f['location']['partial'] is False
                and not f['location']['diagnostic'] and not f['probe_ms'] and not f['flags']
                and int(f['present_result'],16)==0,'Unreliable frame')
        require(math.isfinite(f['epoch']) and f['draw_count']>=0,'Invalid frame')
        if prev:
            require(n==prev['frame']+1 and prev['epoch']<f['epoch'] and prev['module']==f['module'],
                    'Discontinuous frames or module change')
        frames[n]=f
        prev=f
    require(s['frame'] in frames,'Missing anchor')
    times=meta['times']
    require(len(times)>=3 and all(math.isfinite(v) for v in times)
            and all(a<b for a,b in zip(times,times[1:])),'Invalid clip timestamps')
    require(bool(meta['events']),'No events')
    first=meta['events'][0]['at']
    anchor=abs(frames[s['frame']]['epoch']-first)*1000
    require(anchor<=10 and abs(anchor-abs(meta['delta']))<=.25,'Unmatched capture clock')
    groups={n:[] for n in frames}
    for d in s['draws']:
        n=d['frame']
        require(n in groups,'Draw outside archive')
        rows=groups[n]
        require(d['draw_id']==len(rows)+1 and d['seq']==frames[n]['first_seq']+len(rows),
                'Missing, duplicate or reordered draw')
        key=d['material']
        require(d['material_available'] and key in s['materials'] and s['materials'][key]['key']==key
                and int(d['result'],16)==0,'Unverified draw or missing material')
        rows.append(d)
    require(all(len(groups[n])==f['draw_count'] for n,f in frames.items()),'Draw count mismatch')
    return frames,groups

def sampled(m,directory):
    if directory is None: return {}
    slots=sampled_slots(directory,m['ps'])
    if slots is None: return {}
    return {t['slot']:(t['type'],t['id']) for t in m['textures']
            if t['slot'] in slots and t['type']!='com'}

def compare(triple,materials,directory):
    aligned=known=observed=texture_rows=0
    changes=[]
    for rows in zip(*triple):
        if len({(d['kind'],d['primitive_type'],d['primitives']) for d in rows})!=1: continue
        a,b,c=(materials[d['material']] for d in rows)
        if len({(m['rt'],m['width'],m['height'],m['format']) for m in (a,b,c)})!=1: continue
        aligned+=1
        if any(m['unknown_shader'] for m in (a,b,c)): continue
        known+=1
        exact=all(m['actual_state'] for m in (a,b,c))
        observed+=int(exact)
        delta={k:[a[k],b[k]] for k in ('vs','ps') if a[k]==c[k]!=b[k]}
        if a['ps']==b['ps']==c['ps'] and directory is not None:
            ta,tb,tc=(sampled(m,directory) for m in (a,b,c))
            common=ta.keys()&tb.keys()&tc.keys()
            texture_rows+=bool(common)
            for slot in sorted(common):
                if ta[slot]==tc[slot]!=tb[slot]:
                    delta['s'+str(slot)]=[':'.join(ta[slot]),':'.join(tb[slot])]
        if delta:
            index=rows[1]['draw_id']-1
            context=all(0<=j<min(map(len,triple)) and
                        len({(group[j]['kind'],group[j]['primitive_type'],group[j]['primitives'],
                              group[j]['material']) for group in triple})==1 for j in (index-1,index+1))
            changes.append(dict(draw=index+1,actual_state=exact,stable_neighbors=context,aba=delta))
    return dict(aligned=aligned,known=known,actual_states=observed,
                sampled_texture_rows=texture_rows,aba_count=len(changes),
                stable_neighbor_count=sum(x['stable_neighbors'] for x in changes),examples=changes[:6])

def summarize(meta,s,shaders=None):
    frames,groups=validate(meta,s)
    times=meta['times']
    events=[]
    for ev in meta['events']:
        t=ev['at']
        require(math.isfinite(t),'Invalid event time')
        center=min(frames,key=lambda n:abs(frames[n]['epoch']-t))
        dt=1000*abs(frames[center]['epoch']-t)
        result=dict(kind=ev['kind'],repeats=ev['repeats'],nearest_ms=round(dt,3))
        events.append(result)
        lag=re.search(r'\blag=([12])\b',ev.get('detail',''))
        if not lag:
            result['skip']='unknown_lag'
            continue
        lag=int(lag[1])
        i=min(range(len(times)),key=lambda j:abs(times[j]-t))
        if i<lag or i+lag>=len(times) or abs(times[i]-t)>.001:
            result['skip']='no_clip_neighbors'
            continue
        # The detector can drop identical frames. Require matching sample
        # times on both sides. Shift checks expose one-frame uncertainty.
        ns=[center-lag,center,center+lag]
        if dt>10 or any(n not in frames for n in ns):
            result['skip']='outside_window'
            continue
        errs=[1000*abs(frames[n]['epoch']-times[j]) for n,j in zip(ns,[i-lag,i,i+lag])]
        if max(errs)>10:
            result['skip']='misaligned_neighbors'
            continue
        result.update(offset=center-s['frame'],lag=lag,max_delta_ms=round(max(errs),3))
        result['triplet']=compare([groups[n] for n in ns],s['materials'],shaders)
        result['shifted_aba_counts']=[compare([groups[n+k] for n in ns],s['materials'],shaders)['aba_count']
                                      if all(n+k in frames for n in ns) else None for k in (-1,1)]
    return dict(module=frames[s['frame']]['module'],frames=len(frames),draws=len(s['draws']),
                pixel_records=len(s['pixels']),events=events,
                note='Time alignment only. Matching draw positions do not establish pixel coverage or causation.')

def shortlist(root,module):
    """Local timing index. Read only the frame headers, never video or the full draw array."""
    counts=Counter()
    options=[]
    for path in sorted(root.glob('*/meta.json')):
        d=path.parent
        if d.is_symlink(): continue
        try:
            meta=read_local(path,512*1024)
            targets=[e for e in meta['events'] if e['kind']=='shimmer']
            if not targets: continue
            p=d/'draws.json.gz'
            require(p.is_file() and not p.is_symlink(),'Missing archive')
            with gzip.open(p,'rb') as f: prefix=f.read(96*1024).decode('utf-8',errors='replace')
            start=re.search(r'"frames"\s*:\s*\[',prefix)
            require(start is not None,'Missing frame list')
            frames,_=json.JSONDecoder().raw_decode(prefix,start.end()-1)
            require(len(frames)>=3 and len({f['module'] for f in frames})==1,'Mixed or missing module')
            if module and module!=frames[0]['module']: continue
            counts['episodes']+=1
            counts['shimmer']+=len(targets)
            for event in targets:
                dt,i=min((abs(f['epoch']-event['at'])*1000,j) for j,f in enumerate(frames))
                lag=re.search(r'\blag=([12])\b',event.get('detail',''))
                if not lag or dt>10 or min(i,len(frames)-1-i)<int(lag[1]):
                    counts['no_center_or_neighbors']+=1
                    continue
                counts['to_check']+=1
                options.append(dict(folder=d.name,module=frames[i]['module'],repeats=event['repeats'],
                                    nearest_ms=round(dt,3),sheet=(d/'sheet.jpg').is_file()))
        except READ_ERRORS:
            counts['unreadable']+=1
    options.sort(key=lambda t:(not t['sheet'],-t['repeats'],t['nearest_ms']))
    return dict(counts=dict(counts),candidates=options,
                note='Headers only. Check complete draws and timestamps with the single episode command.')

def examine(base,shaders):
    meta=read_local(base/'meta.json',512*1024)
    snapshot=read_local(base/'draws.json.gz',32*1024*1024)
    return summarize(meta,snapshot,shaders)

def verify_batch(root,index,shaders,limit):
    # Do not let several events in the same clip count the draw archive twice.
    verified,rejected={},{}
    total=Counter()
    folders=dict.fromkeys(entry['folder'] for entry in index['candidates'])
    for pos,name in enumerate(list(folders)[:limit]):
        if pos: time.sleep(1)
        try:
            data=examine(root/name,shaders)
            require(all(item['module']==data['module'] for item in index['candidates']
                        if item['folder']==name),'Archive changed after indexing')
        except READ_ERRORS as ex:
            rejected[name]=str(ex)[:180]
            continue
        verified[name]=data
        total['draws']+=data['draws']
        total['pixel_records']+=data['pixel_records']
        for event in data['events']:
            if event['kind']!='shimmer' or 'triplet' not in event: continue
            total['triplets']+=1
            for key in ('aligned','known','actual_states','sampled_texture_rows','aba_count','stable_neighbor_count'):
                total[key]+=event['triplet'][key]
            for key,count in zip(('earlier','later'),event['shifted_aba_counts']):
                if count is not None:
                    total[key+'_triplets']+=1
                    total[key+'_aba']+=count
    return dict(header_counts=index['counts'],unique_candidates=len(folders),checked=len(verified)+len(rejected),
                totals=dict(total),verified=verified,rejected=rejected,
                note='Local only. Totals for aligned draws can include overlapping event windows.')

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('episode',type=Path)
    cli.add_argument('--shaders',type=Path,help='Optional local gfx_sh directory for static SM3 texture references')
    cli.add_argument('--scan',action='store_true',help='Treat the argument as a root of episode directories')
    cli.add_argument('--module',help='Only scan headers for this DLL')
    cli.add_argument('--check',type=int,help='Validate up to N candidate folders after scanning (1 to 32)')
    args=cli.parse_args()
    try:
        base=args.episode
        if args.scan:
            result=shortlist(base,args.module)
            if args.check is not None:
                if not 1<=args.check<=32: cli.error('Choose a limit from 1 to 32')
                result=verify_batch(base,result,args.shaders,args.check)
        else:
            if args.module or args.check is not None: cli.error('--module and --check require --scan')
            result=examine(base,args.shaders)
        print(json.dumps(result,indent=2,allow_nan=False))
    except READ_ERRORS as e:
        cli.error(str(e))

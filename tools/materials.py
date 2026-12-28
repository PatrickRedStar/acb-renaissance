#!/usr/bin/env python3
"""Aggregate local draw-list candidates. Does not read images or run the game."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
from activation import KEYS
from evidence import frame_rows

ROOT=Path(__file__).resolve().parents[1]
SURFACES=ROOT/'next/surfaces'
VS={'3ca97557','4d76bef0'}
RECORDED_PS='4ed5e883'
# The first of two layers binds its colour map to s2.
LAYERED={'f46bd9c9','eccbb5a1'}
LAYERED_PS='54b3e5b5'

def selectors():
    header=(SURFACES/'stone_budget.h').read_text()
    pairs=re.findall(r'\{0x([0-9a-f]{8})u,0x([0-9a-f]{8})u,',header)
    if len(pairs)!=len(KEYS) or {k for n,k in pairs}!=set(KEYS):
        raise ValueError('Material list changed. Check selectors and activation keys.')
    limit=re.search(r'#define SW_MAXF (\d+)',(SURFACES/'stone_mesh.h').read_text())
    if not limit:raise ValueError('Missing face limit')
    return {k:n for n,k in pairs},int(limit[1])

def aggregate(files,target=None,collection=False):
    normal,limit=selectors()
    stats={k:dict(name=KEYS[k],normal=v,bound=0,candidates=0,frames=0,
                  complete_frames=0,complete_candidates=0,vs=Counter(),
                  other_vs=0,other_ps=0,over_limit=0,faces=Counter()) for k,v in normal.items()}
    seen={}
    indexed=missing=partial=covered=total=0
    per_frame=Counter()
    for path in files:
        (frame,expected,digest),rows,lost=frame_rows(path,target=target) if target else frame_rows(path)
        sig=(expected,digest)
        ident=(frame,sig) if collection else frame
        if ident in seen:
            if seen[ident]!=sig:raise ValueError('Conflicting snapshots. Keep runs separate.')
            continue
        seen[ident]=sig
        indexed+=len(rows)
        missing+=lost
        partial+=int(lost>0)
        hits=set()
        count=0
        for _,n,vs,ps,hd,s0,s1,s2 in rows:
            mask,s1,main=(5,s2,LAYERED_PS) if vs in LAYERED else (3,s1,RECORDED_PS)
            if hd&mask!=mask or normal.get(s1)!=s0:continue
            entry=stats[s1]
            entry['bound']+=1
            if vs not in VS|LAYERED:entry['other_vs']+=1
            elif ps!=main:entry['other_ps']+=1
            elif not 1<=n<=limit:entry['over_limit']+=1
            else:
                entry['candidates']+=1
                entry['complete_candidates']+=int(not lost)
                entry['vs'][vs]+=1
                entry['faces'][n]+=1
                count+=1
                hits.add(s1)
        for k in hits:
            stats[k]['frames']+=1
            stats[k]['complete_frames']+=int(not lost)
        covered+=bool(hits)
        per_frame[count]+=1
        total+=count
    if not seen:raise ValueError('No *.draws.gz snapshots')
    for s in stats.values():
        s['common_triangles']=dict(sorted(s.pop('faces').items(),key=lambda x:(-x[1],x[0]))[:5])
    return dict(note='Slot, recorded shader and triangle matches only. No module ID or visibility evidence.',
                target=target,collection=collection,
                snapshots=len(seen),incomplete=partial,missing_rows=missing,indexed=indexed,
                frames_with_candidates=covered,candidates=total,
                candidate_count_histogram=dict(sorted(per_frame.items())),profiles=stats)

if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('folder',type=Path)
    cli.add_argument('--prefix',default='',help='Filename prefix of a single run')
    cli.add_argument('--limit',type=int)
    cli.add_argument('--target',help='Only packed triangle lists with this WxH, format 0x15, flags 0')
    cli.add_argument('--collection',action='store_true',help='Count distinct snapshots across runs, without assuming frame uniqueness')
    args=cli.parse_args()
    if args.limit is not None and args.limit<1:cli.error('Expected a positive limit')
    if args.target and not re.fullmatch(r'[1-9]\d*x[1-9]\d*',args.target):cli.error('Expected WIDTHxHEIGHT')
    files=sorted(p for p in args.folder.glob('*.draws.gz') if p.name.startswith(args.prefix) and p.is_file())
    print(json.dumps(aggregate(files[:args.limit],args.target,args.collection),indent=2))

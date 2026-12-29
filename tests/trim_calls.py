"""Private Trim 02A / 01A census. Print aggregates only, with no visibility claim."""
import argparse
from collections import Counter
import gzip
import hashlib
import json
from pathlib import Path
import re
import sys
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
import materials
from evidence import DIP_TRIANGLELIST, LEGACY_DIP

PAIRS = {'9f798707':'d8486d16','8e294ee9':'6bd034a2'}


def check(condition):
    if not condition:
        raise ValueError('Unexpected trim selectors or drawlist')


def criteria():
    normal, limit = materials.selectors()
    check(all(normal.get(d)==n for d,n in PAIRS.items()))
    root = materials.SURFACES
    programs = (root/'stone_vs.h').read_text().split('swPrograms[4]={')[1].split('};')[0]
    check(set(re.findall(r',0x([0-9a-f]{8})u',programs))==materials.VS|materials.LAYERED)
    mesh = (root/'stone_mesh.h').read_text()
    budget = (root/'stone_budget.h').read_text()
    def define(source,key):
        match = re.search(r'^#define '+key+r' (\d+)$',source,re.M)
        check(match)
        return int(match[1])
    return dict(max_faces=limit, division=define(mesh,'SW_DIV'),
                capacity=define(mesh,'SW_FACES'), active=define(budget,'SW_ACTIVE'),
                vs=sorted(materials.VS), recorded_ps=materials.RECORDED_PS)


def division(faces, cfg):
    # swResolution upper bound, before vertex checks, visibility or admission.
    n, d = cfg['capacity'], cfg['division']
    for k in range(d,1,-1):
        if faces*(k+1)*(k+2)<=n*(d+1)*(d+2) and faces*k*k<=n*d*d:
            return k
    raise ValueError('Unsupported subdivision')


def snapshot(path):
    # Same input rules as evidence.frame_rows. Preserve the topology word:
    # its absence in legacy records cannot establish a triangle list.
    digest, rows = hashlib.sha256(), []
    recorded = indexed = 0
    last = -1
    with gzip.open(path,'rt',encoding='utf-8-sig') as src:
        head = src.readline(256).split()
        check(len(head)==4 and head[0::2]==['кадр','рисований'])
        frame, expected = int(head[1]), int(head[3])
        check(0<=frame<=0xffffffff and 0<=expected<=1000000)
        remaining = 128 << 20
        while raw := src.readline(2049):
            remaining -= len(raw)
            check(remaining>=0 and len(raw)<=2048)
            a = raw.split()
            if not a:
                continue
            check(len(a)==36 and a[7]=='ps' and a[9]=='vs' and a[19]=='текст' and int(a[4],16)==frame)
            idx, kind, mask = int(a[0]), int(a[6],16), int(a[17],16)
            check(last<idx<expected and 0<=mask<=65535)
            last, recorded = idx, recorded+1
            digest.update(raw.encode())
            indexed += int(kind in (DIP_TRIANGLELIST, LEGACY_DIP))
            if mask&3 != 3:
                continue
            d = f'{int(a[21],16):08x}'
            if d not in PAIRS or PAIRS[d]!=f'{int(a[20],16):08x}':
                continue
            faces, ps, vs = int(a[2]), int(a[8],16), int(a[10],16)
            check(all(0<=v<=0xffffffff for v in (faces,ps,vs)))
            rows.append((d,kind,faces,f'{vs:08x}',f'{ps:08x}'))
    return (frame,expected,digest.digest()), rows, expected-recorded, indexed


def common(frequencies):
    return {str(k):v for k,v in sorted(frequencies.items(),key=lambda z:(-z[1],z[0]))[:10]}


def census(files,cfg):
    grouped = {d:Counter() for d in PAIRS}
    broad, strict = Counter(), Counter()
    seen = set()
    duplicates = missing = partial = indexed = both = 0
    for p in files:
        check(p.is_file() and not p.is_symlink() and p.stat().st_size<=32<<20)
        ident,rows,lost,n = snapshot(p)
        if ident in seen:
            duplicates += 1
            continue
        seen.add(ident)
        indexed += n
        missing += lost
        partial += int(lost>0)
        hits, certain = Counter(), Counter()
        for d,kind,faces,vs,ps in rows:
            c = grouped[d]
            c['tagged'] += 1
            if kind not in (DIP_TRIANGLELIST, LEGACY_DIP):
                c['other_topology'] += 1
                continue
            c['bound'] += 1
            c['unknown_vs'] += int(vs=='00000000')
            c['unknown_ps'] += int(ps=='00000000')
            if vs not in cfg['vs']:
                c['other_vs'] += 1
            elif ps!=cfg['recorded_ps']:
                c['other_ps'] += 1
            elif not 1<=faces<=cfg['max_faces']:
                c['over_limit'] += 1
            else:
                hits[d] += 1
                c['faces',faces] += 1
                if kind==LEGACY_DIP:
                    c['legacy_candidates'] += 1
                    continue
                certain[d] += 1
                c['strict',faces] += 1
                c[vs,faces] += 1
                c['division',division(faces,cfg)] += 1
        for d,c in grouped.items():
            for prefix,num in (('',hits[d]),('strict_',certain[d])):
                c[prefix+'frames'] += int(num>0)
                c[prefix+'candidates'] += num
                if not lost:
                    c[prefix+'complete_frames'] += int(num>0)
                    c[prefix+'complete_candidates'] += num
        both += int(len(certain)==2)
        broad[sum(hits.values())] += 1
        strict[sum(certain.values())] += 1
    check(seen)
    profiles = {}
    for d,c in grouped.items():
        def counts(k):
            return Counter({name[1]:v for name,v in c.items() if isinstance(name,tuple) and name[0]==k})
        profile = {k:c[k] for k in ('tagged','other_topology','bound','unknown_vs','unknown_ps',
                   'other_vs','other_ps','over_limit','frames','candidates','complete_frames',
                   'complete_candidates','legacy_candidates','strict_frames','strict_candidates',
                   'strict_complete_frames','strict_complete_candidates')}
        check(c['bound']==c['candidates']+c['other_vs']+c['other_ps']+c['over_limit'])
        check(c['candidates']==c['legacy_candidates']+c['strict_candidates'])
        check(c['strict_candidates']==sum(counts('division').values()))
        profile.update(normal=PAIRS[d],common_triangles=common(counts('faces')),
                       strict_common_triangles=common(counts('strict')),
                       strict_divisions={str(k):v for k,v in sorted(counts('division').items())},
                       strict_vs={vs:dict(calls=sum(counts(vs).values()),common_triangles=common(counts(vs)))
                                  for vs in cfg['vs']})
        profiles[d] = profile
    def totals(hist):
        return dict(frames=len(seen)-hist[0],calls=sum(k*n for k,n in hist.items()),
                    peak=max(hist),above_active=sum(n for k,n in hist.items() if k>cfg['active']))
    return dict(schema=1,snapshots=len(seen),duplicates=duplicates,missing_rows=missing,incomplete=partial,
                indexed=indexed,criteria=cfg,profiles=profiles,inclusive=totals(broad),strict=totals(strict),
                strict_frames_with_both=both,runtime_verified=False,visibility_verified=False)


def inspect(folder):
    check(folder.is_dir() and not folder.is_symlink())
    files=sorted(folder.glob('*.draws.gz'))
    check(0<len(files)<=512)
    result=census(files,criteria())
    archive=json.loads((ROOT/'docs/atlas-draws.json').read_text())
    check(result['snapshots']==archive['snapshots'] and result['missing_rows']==archive['unrecorded'])
    old=json.loads((ROOT/'docs/facades-y6.json').read_text())
    # Historical reference subset. Do not combine counts from overlapping captures.
    reference=dict(snapshots=old['snapshots'],profiles={})
    for d,n in PAIRS.items():
        row=old['profiles'][d]
        check(row['normal']==n)
        reference['profiles'][d]={k:row[k] for k in ('bound','frames','candidates','over_limit')}
    return dict(result,reference_y6=reference)


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('archive',type=Path)
    try:
        report=inspect(cli.parse_args().archive)
    except (OSError,ValueError,TypeError,KeyError,EOFError,zlib.error):
        cli.error('Trim inputs or capture counts differ from the recorded study')
    print(json.dumps(report,indent=2,sort_keys=True))

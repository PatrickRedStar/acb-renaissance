"""Count tagged roof uses and distinguish the wet pass in a private draw archive.

No raw handles, render targets, capture names or frame numbers are exported.
PS/VS keys identify recorded programs, not visible fragments or shader inputs.
"""
import argparse
from collections import Counter
import gzip
import hashlib
import json
from pathlib import Path
import zlib
import re
import subprocess
import sys

NORMAL, COLOUR = 0xEFD0A900, 0xE8A3F3E4
WET = (0x09300EA9, 0xF0B2B110, 0xAEA32AA1)
SHARED, WET_VS, REFLECT = 0x8FCB8F22, 0x4D76BEF0, 0x5FC979A7


def require(ok):
    if not ok:
        raise ValueError('Malformed or unexpected draw archive')


def word(s):
    v = int(s,16)
    require(0 <= v <= 0xffffffff)
    return v


def snapshot(path):
    counts, digest = Counter(), hashlib.sha256()
    previous, actual, pending = -1, 0, None
    with gzip.open(path,'rt',encoding='utf-8-sig') as src:
        head = src.readline(256).split()
        require(len(head)==4 and head[0::2]==['кадр','рисований'])
        frame, expected = int(head[1]), int(head[3])
        require(0<=frame<=0xffffffff and 0<=expected<=1000000)
        remaining = 128 << 20
        while raw := src.readline(2049):
            remaining -= len(raw)
            require(remaining>=0 and len(raw)<=2048)
            a = raw.split()
            if not a:
                continue
            require(len(a)==36 and a[7]=='ps' and a[9]=='vs' and a[19]=='текст' and int(a[4],16)==frame)
            idx, mask = int(a[0]), int(a[17],16)
            require(previous<idx<expected and 0<=mask<=65535)
            digest.update(raw.encode())
            previous, actual = idx, actual+1
            ps, vs = word(a[8]), word(a[10])
            # Only HD-tagged slots carry texture keys. A nonzero unmarked
            # word can be a transient handle and must not enter the report.
            tags = {}
            while mask:
                bit = mask & -mask
                j = bit.bit_length()-1
                tags[j] = word(a[20+j])
                mask -= bit
            s0, s1, s2 = tags.get(0), tags.get(1), tags.get(2)
            if pending:
                owner, ix, oldvs, rt = pending
                if idx!=ix+1:
                    counts['next',owner,'unrecorded'] += 1
                elif not ps or not vs or not oldvs:
                    counts['next',owner,'unknown_program'] += 1
                elif ps==REFLECT and vs==oldvs:
                    matched = rt==a[12:14] and s0==WET[2] and tags.get(4)==WET[1]
                    counts['next',owner,'matched' if matched else 'other_reflection'] += 1
                else:
                    counts['next',owner,'other'] += 1
                pending = None
            roof = s0==NORMAL and s1==COLOUR
            wet = (s0,s1,s2)==WET
            if ps==SHARED:
                counts['shared','roof' if roof else 'wet_triple' if wet else 'other_or_unknown'] += 1
            if s2==WET[2]:
                counts['mask','roof' if roof else 'wet_triple' if wet else 'other_or_unknown'] += 1
            programs = f'{ps:08x}/{vs:08x}'
            if roof or wet:
                pending = 'roof' if roof else 'wet_triple', idx, vs, a[12:14]
            if wet:
                counts['wet',programs] += 1
            if NORMAL not in tags.values() and COLOUR not in tags.values():
                continue
            for slot, key in tags.items():
                if key in (NORMAL,COLOUR):
                    counts['slot','normal' if key==NORMAL else 'colour',f's{slot}'] += 1
            if roof:
                role = 'canonical'
            elif s0==COLOUR and s1==NORMAL:
                role = 'reversed'
            elif NORMAL in tags.values() and COLOUR in tags.values():
                role = 'both_other_slots'
            else:
                role = 'normal_only_tagged' if NORMAL in tags.values() else 'colour_only_tagged'
            counts['usage',role] += 1
            if not roof:
                counts['elsewhere',role,programs] += 1
                bound = (1 if s1==COLOUR else 0)+(2 if s2==COLOUR else 0)
                counts['bound',f'{ps:08x}',str(bound)] += 1
                continue
            if s2 is not None:
                group = f'{s2:08x}' if s2 else 'tagged_zero'
            else:
                try:
                    group = 'unmarked_nonzero' if int(a[22],16) else 'unmarked_zero'
                except ValueError:
                    group = 'unmarked_other'
            counts['s2',group] += 1
            counts['by_program',programs,group] += 1
            counts['programs',programs] += 1
            counts['triangles'] += int(word(a[6])==0x402)
            counts['unknown_ps'] += int(not ps)
            counts['unknown_vs'] += int(not vs)
            counts['same_film_program'] += int(ps==SHARED and vs==WET_VS)
    if pending:
        owner, ix, _, _ = pending
        counts['next',owner,'end_of_frame' if ix+1==expected else 'unrecorded'] += 1
    counts['frames'] = int(counts['usage','canonical']>0)
    counts['wet_frames'] = int(any(k[0]=='wet' for k in counts))
    counts['lost'] = expected-actual
    counts['records'] = actual
    return (frame,expected,digest.digest()), counts


def program_reads(counts, folder):
    sys.path.insert(0,str(Path(__file__).resolve().parent))
    from test_lineage import fnv
    tally=Counter()
    for key,n in counts.items():
        if not isinstance(key,tuple) or key[0]!='bound':
            continue
        _,ps,mask=key
        if ps=='00000000':
            tally['unknown']+=n
            continue
        file=folder/(ps+'.ps')
        require(not file.is_symlink() and file.is_file() and 4<=file.stat().st_size<=65536)
        raw=file.read_bytes()
        require(fnv(raw)==ps)
        asm=subprocess.run(['vkd3d-compiler','-x','d3dbc','-b','d3d-asm'],input=raw,
                           stdout=subprocess.PIPE,timeout=10,check=True).stdout.decode()
        require(asm.startswith('ps_3_0'))
        used=set()
        for line in asm.splitlines():
            if line.startswith('texld'):
                match=re.search(r', s(\d+)\b',line)
                require(match)
                used.add(int(match[1]))
        modes=[f's{i}' for i in (1,2) if int(mask)&i and i in used]
        tally['_'.join(modes) if modes else 'unused']+=n
    return dict(tally)


def inspect(folder, reference=None, shaders=None):
    seen, counts = set(), Counter()
    require(folder.is_dir() and not folder.is_symlink())
    paths = sorted(folder.glob('*.draws.gz'))
    require(0<len(paths)<=512)
    for path in paths:
        require(path.is_file() and not path.is_symlink() and path.stat().st_size<=32<<20)
        identity, sample = snapshot(path)
        if identity not in seen:
            counts.update(sample)
            seen.add(identity)

    def group(*prefix):
        return dict(sorted((k[-1],n) for k,n in counts.items()
                           if isinstance(k,tuple) and k[:-1]==prefix))

    usage, programs, s2 = group('usage'), group('programs'), group('s2')
    calls = counts['usage','canonical']
    following = {tag:group('next',tag) for tag in ('roof','wet_triple')}
    wet = group('wet')
    require(sum(programs.values())==sum(s2.values())==sum(following['roof'].values())==calls)
    require(sum(wet.values())==sum(following['wet_triple'].values()))
    if reference is not None:
        baseline = reference['pairs'][f'{COLOUR:08x}']
        require(len(seen)==reference['snapshots'] and counts['lost']==reference['unrecorded']
                and baseline==dict(frames=counts['frames'],calls=calls,
                                   indexed_triangles_calls=counts['triangles'],ps_vs_calls=programs))
    reads=program_reads(counts,shaders) if shaders is not None else None
    if reads is not None:
        require(sum(reads.values())==sum(usage.values())-calls)
    return dict(schema=1,other_reads=reads,snapshots=len(seen),duplicates=len(paths)-len(seen),records=counts['records'],
                unrecorded=counts['lost'],frames=counts['frames'],calls=calls,
                indexed_triangles_calls=counts['triangles'],ps_vs_calls=programs,
                unknown_ps=counts['unknown_ps'],unknown_vs=counts['unknown_vs'],s2=s2,
                ps_vs_s2={k:group('by_program',k) for k in programs},
                uses=usage,slot_bindings={k:group('slot',k) for k in ('normal','colour')},
                other_ps_vs={k:group('elsewhere',k) for k in usage if k!='canonical'},
                shared_ps_calls=group('shared'),wet_s2_calls=group('mask'),
                roof_with_film_ps_vs=counts['same_film_program'],wet_triple_frames=counts['wet_frames'],
                wet_triple_ps_vs=wet,following=following)


if __name__=='__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('archive',type=Path)
    cli.add_argument('shaders',type=Path)
    args = cli.parse_args()
    try:
        baseline = Path(__file__).resolve().parents[1]/'docs/atlas-draws.json'
        report = inspect(args.archive,json.loads(baseline.read_text()),args.shaders)
    except (OSError,ValueError,KeyError,EOFError,zlib.error):
        cli.error('Invalid input or archive differs from reviewed atlas study')
    print(json.dumps(report,indent=2,sort_keys=True))

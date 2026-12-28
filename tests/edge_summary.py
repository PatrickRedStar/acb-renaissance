"""Verify the swept-wall INTZ probe. Retain numeric RGB changes, no images."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
from statistics import mean

ROOT=Path(__file__).resolve().parents[1]
FIELDS=('outer','whole','channel')

def require(ok):
    if not ok:
        raise ValueError('Inconsistent moving edge fixture')

def shader(header,name):
    text=header.split('Wf'+name+'Code[] = {')[1].split('}')[0]
    words=[int(s,16) for s in re.findall(r'0x[0-9a-f]{8}',text)]
    require(words[-1]==0xffff)
    return b''.join(n.to_bytes(4,'little') for n in words)

def parse(lines,holdout=False):
    checks=('open','blocked-source','foreground','half-source','day','stale','repeat')
    require(len(lines)==7+8*34+1 and lines[-1]=='PASS')
    require(all(line.startswith(name+' draws=') for line,name in zip(lines,checks)))
    groups=[]
    for sweep in range(8):
        group=sweep%4
        distance=4 if sweep<4 else 8
        values={k:[] for k in FIELDS}
        start=7+sweep*34
        tags=f'fire={group//2} motion={group%2}'
        for i in range(32):
            prefix=f'ANGLE {tags} deg={(i+.5*holdout)*11.25:.2f} '
            m=re.fullmatch(re.escape(prefix)+r'outer=(\d+),(\d+) whole=(\d+),(\d+) channel=(\d+),(\d+)',lines[start+i])
            require(m)
            row=list(map(int,m.groups()))
            for j,name in enumerate(FIELDS):
                values[name].append(row[2*j:2*j+2])
            require(all(0<row[k+4]<=min(255,row[k])<=row[k]<=row[k+2] for k in (0,1)))
        wins=[a>b for a,b in values['outer']]
        worst={key:[max(v) for v in zip(*pairs)] for key,pairs in values.items()}
        averages=[mean(v) for v in zip(*values['outer'])]
        def two(key):
            return ','.join(map(str,worst[key]))
        expected=(f'EDGE {tags} frames=1728 wins={sum(wins)}/32 main={sum(wins[::4])}/8 '
                  f'peak={two("outer")} mean={averages[0]:.2f},{averages[1]:.2f} '
                  f'whole={two("whole")} channel={two("channel")} blocked=0')
        require(lines[start+32]==expected and all(wins[::4]) and averages[0]>averages[1]
                and worst['outer'][0]>worst['outer'][1])
        m=re.fullmatch(f'TAIL distance={distance} '+r'ge4=(\d+),(\d+) ge8=(\d+),(\d+) ge16=(\d+),(\d+)',
                       lines[start+33])
        require(m)
        tail=list(map(int,m.groups()))
        for i in range(2):
            require(tail[i]>=tail[i+2]>=tail[i+4])
            require(all((tail[i+2*j]>0)==(worst['channel'][i]>=4<<j) for j in range(3)))
        groups.append(dict(distance=distance,source=('lamp','fire')[group//2],motion=bool(group%2),
                           changes_ge4=tail[:2],changes_ge8=tail[2:4],changes_ge16=tail[4:],
                           improved=sum(wins),worst=worst,outer_by_angle=values['outer'],
                           whole_improved=sum(a>b for a,b in values['whole']),
                           channel_regressions=sum(a<b for a,b in values['channel'])))
    return groups

def summarize(lab,dll,holdout=False):
    exe=(lab/'edge.exe').read_bytes()
    module=dll.read_bytes()
    header=(ROOT/'next/light/waft_code.h').read_text()
    for part in ('Vertex','Pixel'):
        bytecode=shader(header,part)
        require(exe.count(bytecode)==module.count(bytecode)==1)
    groups=parse((lab/'edge-test.txt').read_text(encoding='ascii').splitlines(),holdout)
    return dict(candidate=sha256(module).hexdigest(),fixture=sha256(exe).hexdigest(),
                pixel_sha256=sha256(shader(header,'Pixel')).hexdigest(),
                width=640,height=360,frames=13824,angle_step=11.25,steps_per_sweep=27,
                start_ms=51500 if holdout else 37000,first_angle=5.625 if holdout else 0,
                columns=['fixed','distributed'],groups=groups)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('lab',type=Path)
    p.add_argument('--dll',type=Path,default=ROOT/'dist/gfx_roma01.dll')
    p.add_argument('--holdout',action='store_true')
    args=p.parse_args()
    print(json.dumps(summarize(args.lab,args.dll,args.holdout),indent=2,allow_nan=False))

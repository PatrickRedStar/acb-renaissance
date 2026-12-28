"""Verify paired pebble sweeps and optionally export their masks for local viewing."""
import argparse
import base64
import collections
import hashlib
import json
from pathlib import Path
import re
import struct
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import pebble_lab

OLD = '025ad883fb4af692d0cfd9da9dbfd94db63c4a2de15960e55497ab062fc24649'
SIZE = 160
STRIDE = SIZE*SIZE//8
V = struct.Struct('<3f5I')


def check(ok, what):
    if not ok:
        raise ValueError(what)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify(lab, header, alt):
    report = json.loads((lab/'pebble-inputs.json').read_text())
    target = {'dressing.h':header, pebble_lab.SHADER:pebble_lab.VS_SHA,
              'pebble.exe':digest(lab/'pebble.exe')}
    for name in ('pebble_gpu.c', 'pebble_lab.py'):
        target[name] = digest(HERE/name)
    check(report == dict(schema=1,sha256=target), 'Different fixture inputs')
    check(all(digest(lab/k) == v for k,v in target.items()), 'Modified fixture')
    check((lab/'pebble-test.txt').read_text().splitlines() ==
          [f'PEBBLE holdout={int(alt)} reads=19296','PASS'], 'Incomplete sweep')
    check((lab/'masks.bin').stat().st_size == 19296*STRIDE, 'Invalid mask size')
    check((lab/'vertices.bin').stat().st_size == V.size*25*12, 'Invalid vertex count')
    return target['pebble.exe']


def unpack(vertices, site):
    """Object-space coordinates, RGB and packed shade normals of the submitted mesh."""
    ix,iy,tag = site
    x,y = (int(ix)+.25)/256, (int(iy)+.25)/256
    result = []
    for vx,vy,vz,n,tint_space,c,uv,ao in V.iter_unpack(vertices):
        xyz = [round(1000*v,5) for v in (vx/262136-x,vy/262136-y,vz/262136)]
        check(abs(xyz[0])<55 and abs(xyz[1])<55 and -19.01<=xyz[2]<40.1, 'Position')
        check(tint_space==0x337f7ffe and uv==0x663344ab and ao&0xffff00ff==0x93950000
              and n>>24==0xb1 and c>>24==255, 'Unexpected vertex data')
        normal = [((n>>s)&255)-127 for s in (0,8,16)]
        check(15500 < sum(v*v for v in normal) < 16750, 'Normal length')
        result.append(xyz + normal + [(c>>s)&255 for s in (16,8,0)] + [(ao>>8)&255])
    for i in range(0,25,5):
        for j,k in ((1,0),(3,2),(4,4)):
            a,b = result[i+j],result[(i+5+k)%25]
            check(a[:3]==b[:3] and a[9]==b[9], 'Open edge')
    return dict(tag=tag,mesh=result)


def encode(bits):
    # Three bytes per horizontal run. The GPU crop has an empty one-pixel border.
    runs = bytearray()
    while bits:
        lo = (bits & -bits).bit_length()-1
        tail = bits >> lo
        length = (tail ^ (tail+1)).bit_length()-1
        y,x = divmod(lo,SIZE)
        check(0<x and x+length<SIZE and 0<y<SIZE-1, 'Clipped silhouette')
        runs.extend((x,y,length))
        bits ^= ((1<<length)-1)<<lo
    return base64.b64encode(runs).decode('ascii')


def measure(row,alt):
    check(len(row)==67 and row[0] and row[1] and row[0]==row[-1], 'Camera return')
    frames = row[1:-1]
    check(not any(frames[42 if alt else 64:]), 'Visible after fade')
    pulses = sum(((a^b)&(b^c)).bit_count() for a,b,c in zip(frames,frames[1:],frames[2:]))
    result = dict(close=row[0].bit_count(),four_m=frames[0].bit_count(),
                  six_m=frames[32].bit_count(),sweep=sum(i.bit_count() for i in frames),
                  pulses=pulses,gained=0,area_grew=0,returns=0,center_only=0,peak_delta=0)
    for a,b in zip(frames,frames[1:]):
        result['gained'] += (b&~a).bit_count()
        result['area_grew'] += int(b.bit_count()>a.bit_count())
        result['peak_delta'] = max(result['peak_delta'],(a^b).bit_count())
        if not a and b:
            result['returns'] += 1
            result['center_only'] += int(b==1<<(104*SIZE+80))
    return result


def compare(labs, alt, collect):
    tags = re.findall(r'\{(\d+),(\d+),0x([a-f0-9]{8})u\}',(HERE/'pebble_gpu.c').read_text())
    check(len(tags)==24 and len(set(t[2] for t in tags))==24, 'Expected 24 fixed roots')
    meshes = [(lab/'vertices.bin').read_bytes() for lab in labs]
    summary,local = {},[]
    for grade in ('flat','up','down'):
        summary[grade] = dict(before=collections.Counter(),after=collections.Counter(),
                              close_changed=0,close_xor=0,more_pulses=0,fewer_pulses=0)
    with (labs[0]/'masks.bin').open('rb') as previous,(labs[1]/'masks.bin').open('rb') as current:
        for index in range(12):
            site = tags[index+12*alt]
            a,b = [unpack(data[index*800:(index+1)*800],site) for data in meshes]
            check(a['mesh']!=b['mesh'], 'Unchanged mesh')
            chart = dict(tag=a['tag'],before=a['mesh'],after=b['mesh'],masks=[])
            for axis in range(8):
                for group in summary.values():
                    rows = [[int.from_bytes(f.read(STRIDE),'little') for _ in range(67)]
                            for f in (previous,current)]
                    old,new = [measure(x,alt) for x in rows]
                    for key,data in [('before',old),('after',new)]:
                        agg = group[key]
                        peak = data.pop('peak_delta')
                        agg['peak_delta'] = max(peak,agg['peak_delta'])
                        agg.update(data)
                    group['more_pulses'] += int(new['pulses']>old['pulses'])
                    group['fewer_pulses'] += int(new['pulses']<old['pulses'])
                    xor = rows[0][0]^rows[1][0]
                    group['close_changed'] += int(bool(xor))
                    group['close_xor'] += xor.bit_count()
                    if collect:
                        chart['masks'].append([[encode(n) for n in row[:-1]] for row in rows])
            if collect:
                local.append(chart)
    return summary,local


def main(args):
    new = digest(HERE.parent/'next/dressing/dressing.h')
    labs = [args.primary,args.other]
    report = dict(schema=1,before=OLD,after=new,fixture=digest(HERE/'pebble_gpu.c'),
                  reads_per_build=38592,trajectories=576,frames_per_trajectory=67)
    charts = []
    builds = None
    for alt,(pair,name) in enumerate(zip(labs,('primary','holdout'))):
        keys = [verify(l,h,alt) for l,h in zip(pair,(OLD,new))]
        if builds is None:
            builds = keys
        check(keys==builds and keys[0]!=keys[1], 'Executable differs between samples')
        report[name],data = compare(pair,alt,args.local is not None)
        charts.extend(data)
    if args.local:
        target = args.local.resolve()
        check(target.suffix=='.json' and not any((d/'.git').exists() or
              (d/'ACBSP.exe').exists() for d in target.parents), 'Use a private work directory')
        with target.open('x') as out:
            json.dump(dict(metrics=report,sites=charts),out,separators=(',',':'),allow_nan=False)
    print(json.dumps(report,indent=2,allow_nan=False))


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--primary',nargs=2,type=Path,required=True)
    parser.add_argument('--other',nargs=2,type=Path,required=True)
    parser.add_argument('--local',type=Path)
    main(parser.parse_args())

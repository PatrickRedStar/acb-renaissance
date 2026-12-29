"""Verify the herb comparison and export only aggregate data to stdout."""
import argparse
import base64
import csv
from collections import defaultdict
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
import zlib

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0,str(HERE))
import spikes_lab

SOURCES = ('next/dressing/dressing.h', 'tests/spikes_cpu.h', 'tests/rosette.c',
           'tests/spikes_gpu.h', 'tests/spikes_lab.py', 'tests/spikes_summary.py',
           'tests/dressing_gpu.c', 'tests/pebble_cpu.c', 'tests/spikes_cost.c',
           'tests/check_spikes_view.cjs', 'tools/spikes_view.html')


def check(ok, text):
    if not ok:
        raise ValueError(text)


def digest(p):
    return sha256(p.read_bytes()).hexdigest()


def seeds():
    def mix(h):
        h = (h ^ (h >> 16))*0x7feb352d & 0xffffffff
        h = (h ^ (h >> 15))*0x846ca68b & 0xffffffff
        return h ^ (h >> 16)
    counts = [0]*3
    keys = {}
    for i in range(1024*1024):
        pos = (i*174317+8401) & 1048575
        h = mix(((pos % 1024)*73856093 ^ (pos // 1024)*19349663 ^ 0x31995b3d) & 0xffffffff)
        if (h & 255)>=34 or (h & 0x300)!=0x300:
            continue
        key = mix(h ^ 0x5bc23ad4) >> 29
        heads = 1 if key<2 else 2 if key==2 else 0
        if heads and counts[heads]<8:
            keys[2*counts[heads]+heads] = f'{h:08x}'
        counts[heads] += 1
        if sum(counts)==4096:
            break
    check(counts==[2549,1035,512] and len(set(keys.values()))==16, 'Changed root selection')
    return keys, counts


def png(data, size):
    def chunk(tag, b):
        return struct.pack('>I',len(b))+tag+b+struct.pack('>I',zlib.crc32(tag+b))
    header = struct.pack('>IIBBBBB',size,size,8,0,0,0,0)
    rows = b''.join(b'\0'+data[i:i+size] for i in range(0,len(data),size))
    binary = (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',header)+chunk(b'IDAT',zlib.compress(rows,6))
              +chunk(b'IEND',b''))
    return 'data:image/png;base64,'+base64.b64encode(binary).decode()


def masks(lab,label,axis,kind,size,n):
    data = (lab/f'{label}-{kind}.bin').read_bytes()
    check(len(data)==size*size*n*2 and data.count(0)+data.count(255)==len(data),'Invalid mask')
    a = (axis-1)*n*size*size
    return [data[a+j*size*size:a+(j+1)*size*size] for j in range(n)]


def trajectory(rows,root,near,half):
    check(len(rows)==65, 'Incomplete walk')
    pulses = covered = peak = last = returns = 0
    depth = None
    gone = False
    for i,r in enumerate(rows):
        check(r['root']==root and int(r['step'])==i and float(r['meters'])==4+i/16, 'Wrong walk')
        t = i/64
        check(abs(float(r['fade'])-t*t*(3-2*t))<1e-7, 'Wrong distance fade')
        pixels,gain,loss,top,aba,*z = [int(r[k]) for k in (
            'visible','gained','lost','top','pulses','z_front','z_back','z_both')]
        check(min(pixels,gain,loss,aba)>=0 and max(gain,loss,pixels)<=192*192, 'Illegal counts')
        check(0<=z[2]<=min(z[:2]) and min(z[:2])>0 and (depth is None or depth==z),'Depth mismatch')
        depth = z
        check((not pixels and top==640) or (pixels and 416<top<607),'Mask bounds')
        if not i:
            check(not gain+loss+aba and pixels==near.count(255)>0,'Start mask')
        else:
            check(gain<=pixels and loss<=last and pixels+loss==last+gain and
                  aba<=gain+loss and (i>=2 or aba==0),'Step counts')
            peak = max(peak,abs(pixels-last))
        if i==32:
            check(pixels==half.count(255)>0,'Half fade')
        if gone and pixels:
            returns += 1
        gone = pixels==0
        covered += pixels
        last = pixels
        pulses += aba
    check(not last and peak*4<near.count(255),'End or abrupt loss')
    return dict(visible=near.count(255),mid=half.count(255),pulses=pulses,depth=depth,
                covered=covered,returns=returns,peak_pct=round(100*peak/near.count(255),3))


def totals(items):
    result = {}
    for key in ('old','new'):
        sums = {field:sum(row[key][field] for row in items)
                for field in ('visible','mid','covered','pulses','returns')}
        sums['per_1000'] = round(1000*sums['pulses']/sums['covered'],4)
        sums['peak_pct'] = max(row[key]['peak_pct'] for row in items)
        result[key] = sums
    diffs = [r['new']['pulses']-r['old']['pulses'] for r in items]
    rates = [r['new']['pulses']*r['old']['covered'] - r['old']['pulses']*r['new']['covered']
             for r in items]
    result.update(rate_reduced=sum(x<0 for x in rates),rate_equal=rates.count(0),
                  rate_increased=sum(x>0 for x in rates))
    result.update(reduced=sum(x<0 for x in diffs),equal=diffs.count(0),increased=sum(x>0 for x in diffs),
                  changed=sum(r['delta']>0 for r in items),smallest_delta=min(r['delta'] for r in items))
    return result


def summarize(lab,viewer):
    candidate = digest(ROOT/'dist/gfx_roma01.dll')
    check((lab/'dressing-test.txt').read_text().splitlines()[-1]=='PASS','Missing result')
    manifest = json.loads((lab/'inputs.json').read_text())
    check(manifest.pop('candidate')==candidate,'Wrong candidate')
    check(set(manifest)=={'dressing.h','6ee815b7.vs','spikes_gpu.h','spikes.c','spikes.exe',
                         'run.sh','launch.sh'} and all(digest(lab/n)==v for n,v in manifest.items()),
          'Stand inputs differ')
    check((lab/'spikes.c').read_bytes()==spikes_lab.source()
          and manifest['dressing.h']==digest(ROOT/'next/dressing/dressing.h')
          and manifest['spikes_gpu.h']==digest(HERE/'spikes_gpu.h')
          and manifest['6ee815b7.vs']==spikes_lab.VS_SHA,'Different geometry or shader')
    keys,counts = seeds()
    flights = defaultdict(list)
    with (lab/'spikes.csv').open() as f:
        for r in csv.DictReader(f):
            flights[r['label'],int(r['axis'])].append(r)
    check(len(flights)==64,'Series count')
    items = []
    clip = []
    for i in range(1,17):
        for axis in (1,2):
            row = dict(id=i,axis=axis,heads=1+(i-1)%2)
            images = []
            for side in ('old','new'):
                label = f'{side}-{i:02d}'
                near,half = masks(lab,label,axis,'masks',192,2)
                large, = masks(lab,label,axis,'large',640,1)
                check(large.count(255)>0,'Missing closeup')
                if axis==1:
                    a,b,c = [int(flights[label,axis][0][k]) for k in ('z_front','z_back','z_both')]
                    # The exact front/back union is checked pixel by pixel in the
                    # depth draw. The other projection clips triangles at z=0
                    # before rasterization and can round a boundary differently.
                    clip.append(abs((a+b-c)-large[:560*640].count(255)))
                    check(clip[-1]<=4,'Unmatched clipped coverage')
                data = trajectory(flights[label,axis],keys[i],near,half)
                images.append(near)
                if viewer:
                    data.update(large=png(large,640),near=png(near,192),half=png(half,192))
                row[side]=data
            row['delta']=sum(x!=y for x,y in zip(*images))
            check(row['delta']>0,'Missing shape change')
            items.append(row)
    result = dict(schema=1,candidate=candidate,root_counts=counts,roots=16,views=2,steps=65,frames=4160,
                  motion=digest(lab/'spikes.csv'),inputs={n:digest(ROOT/n) for n in SOURCES},
                  fixture=manifest['spikes.exe'],max_clip_delta=max(clip),all=totals(items),city_verified=False,installed=False)
    for k,n in [('single',1),('double',2)]:
        result[k]=totals([r for r in items if r['heads']==n])
    for k,n in [('side',1),('angled',2)]:
        result[k]=totals([r for r in items if r['axis']==n])
    if viewer:
        check(viewer.suffix=='.html' and not viewer.is_relative_to(ROOT) and not viewer.exists()
              and not any((p/'ACBSP.exe').exists() for p in viewer.parents),'Use new private output')
        page = (ROOT/'tools/spikes_view.html').read_text()
        check(page.count('__SPIKES__')==1,'Viewer template')
        payload = json.dumps(dict(candidate=candidate,rows=items),separators=(',',':'),allow_nan=False)
        viewer.write_text(page.replace('__SPIKES__',payload))
        result['viewer']=digest(viewer)
    return result


if __name__=='__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('lab',type=Path)
    p.add_argument('--viewer',type=Path)
    args = p.parse_args()
    print(json.dumps(summarize(args.lab.resolve(),args.viewer.resolve() if args.viewer else None),
                     allow_nan=False,indent=2))

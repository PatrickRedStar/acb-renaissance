#!/usr/bin/env python3
"""Replay the first second of the standard particle test at 30 Hz and 4 m.

python3 -I -B tests/point_replay.py NEW_LAB [--light-dir NEXT_LIGHT]
(cd NEW_LAB && bash run.sh replay.exe)
python3 -I -B tests/point_replay.py --check NEW_LAB MAIN_LAB/point-test.txt
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from waft_point import fixture, once

HEADERS = ('waft.h','waft_math.h','waft_code.h')
BASE = ('atmos.c','waft_gpu.py','waft_point.py','waft_point.c')
BG = bytes((24,39,57))
SIZE = 640*360*3
NAMES = [s+'-'+m+'.rgb' for s in ('lamp','fire') for m in ('open','fixed','moving')]
FIELDS = 'rgb lit ge8 ge16 peak aba8 aba16'.split()


def capture():
    # Keep the actual triplet path, including the depth mask and controls.
    c = (HERE / 'waft_point.c').read_text()
    c = once(c, 'z<=10', 'z<=4')
    c = once(c, 'k<6;k++) for(int r=0;r<3;', 'k<1;k++) for(int r=0;r<1;')
    c = once(c, 'rows==216 && frames==17064 && day==12',
             'rows==6 && frames==186 && day==6')
    c = once(c, '    D3DLOCKED_RECT lock;', '''    static BYTE pixels[H][W*3];
    REQUIRE(W==640 && H==360 && bg==0x79182739u);
    D3DLOCKED_RECT lock;''')
    c = once(c, '            DWORD p=line[x];', '''            DWORD p=line[x];
            pixels[y][3*x]=(BYTE)(p>>16);
            pixels[y][3*x+1]=(BYTE)(p>>8);
            pixels[y][3*x+2]=(BYTE)p;''')
    return once(c, '    OK(IDirect3DSurface9_UnlockRect(copy));', '''    OK(IDirect3DSurface9_UnlockRect(copy));
    if(!day) {
        REQUIRE(hz==30 && angle==0 && depth_m==4 && view>=0 && view<VIEWS);
        char name[64];
        int n=snprintf(name,sizeof(name),"%s-%s.rgb",nhs?"fire":"lamp",labels[view]);
        REQUIRE(n>0 && n<(int)sizeof(name));
        FILE *f=fopen(name,i?"ab":"wb");
        REQUIRE(f && fwrite(pixels,1,sizeof(pixels),f)==sizeof(pixels));
        REQUIRE(!fclose(f));
    }''')


def build(lab, light):
    if lab.exists() or lab.is_relative_to(HERE.parent) or lab.is_relative_to(light) or (
            lab.parent/'ACBSP.exe').exists():
        raise ValueError('Use a new private lab outside the project, input tree and game')
    lab.mkdir(mode=0o700)
    with tempfile.TemporaryDirectory(dir=lab) as tmp:
        folder = Path(tmp)
        for name in HEADERS:
            shutil.copyfile(light/name, folder/name)
        (folder/'test.c').write_text(once(fixture(), 'point-test.txt', 'replay-test.txt'))
        (folder/'waft_point.c').write_text(capture())
        subprocess.run(['i686-w64-mingw32-gcc','-std=c11','-O2','-msse2','-mfpmath=sse',
                        '-Wall','-Wextra','-Werror','-static','-Wl,--no-insert-timestamp',
                        '-DPOINT_HOLDOUT=0','-DPOINT_START=37000u','test.c','-o','replay.exe',
                        '-ld3d9','-lgdi32','-luser32','-lm'], cwd=folder, check=True)
        shutil.copyfile(folder/'replay.exe', lab/'replay.exe')
        inputs = [folder/n for n in (*HEADERS,'replay.exe')] + [HERE/n for n in (*BASE,'point_replay.py')]
        digest = {f.name:sha256(f.read_bytes()).hexdigest() for f in inputs}
        (lab/'replay-inputs.json').write_text(json.dumps(digest, sort_keys=True, indent=2)+'\n')
    for name in ('run.sh','launch.sh'):
        shutil.copyfile(HERE/name, lab/name)


def rows(log, replay):
    lines = log.read_text().splitlines()
    total = 'rows=6 frames=186 day=6' if replay else 'rows=216 frames=17064 day=12'
    if lines[-2:] != ['POINTS holdout=0 base=37000 '+total,'PASS']:
        raise ValueError('Expected a complete standard run in '+log.name)
    selected = {}
    pattern = (r'POINT fire=([01]) z=4 hz=30 start=37000 deg=0\.00 mode=(open|fixed|moving) frames=31'
               + ''.join(' '+key+r'=([0-9]+)' for key in FIELDS))
    for line in lines:
        match = re.fullmatch(pattern, line)
        if match:
            name = ('fire' if match[1]=='1' else 'lamp')+'-'+match[2]+'.rgb'
            if name in selected:
                raise ValueError('Repeated POINT for '+name)
            selected[name] = dict(zip(FIELDS,map(int,match.groups()[2:])))
    if set(selected) != set(NAMES):
        raise ValueError('Missing POINT in '+log.name)
    return selected


# Skip runs of complete background pixels without losing RGB byte alignment.
SCAN = re.compile(b'(?:'+BG+b'){1,640}|(...)', re.S)


def measure(path):
    if path.stat().st_size != SIZE*31:
        raise ValueError('Wrong RGB length for '+path.name)
    digest = sha256()
    s = dict.fromkeys(FIELDS,0)
    a,b = {},{}
    with path.open('rb') as f:
        for i in range(31):
            frame = f.read(SIZE)
            if len(frame)!=SIZE:
                raise ValueError('Truncated '+path.name)
            digest.update(frame)
            c = {}
            for m in SCAN.finditer(frame):
                if m[1] is None:
                    continue
                pos = m.start()//3
                if not (168<=pos//640<192 and 308<=pos%640<332):
                    c[pos] = m[1]
            s['lit'] += len(c)
            s['rgb'] += sum(map(sum,c.values())) - sum(BG)*len(c)
            if i:
                for pos in b.keys() | c.keys():
                    channels = list(zip(a.get(pos,BG), b.get(pos,BG), c.get(pos,BG)))
                    jump = max(abs(y-z) for _,y,z in channels)
                    s['peak'] = max(s['peak'],jump)
                    for t in (8,16):
                        s['ge'+str(t)] += jump>=t
                        s['aba'+str(t)] += i>=2 and any(
                            abs(x-z)<=2 and min(abs(x-y),abs(y-z))>=t for x,y,z in channels)
            a,b = b,c
    return digest.hexdigest(),s


def check(lab, original):
    report = lab/'replay-check.json'
    expected = rows(original,False)
    if rows(lab/'replay-test.txt',True) != expected:
        raise ValueError('Different readback statistics in the two runs')
    inputs = json.loads((lab/'replay-inputs.json').read_text())
    main = original.with_name('point-inputs.json')
    if main.exists():
        ref = json.loads(main.read_text())['sha256']
        for key in (*HEADERS,*BASE):
            if inputs[key] != ref[key]:
                raise ValueError('Different input '+key)
    if inputs['replay.exe'] != sha256((lab/'replay.exe').read_bytes()).hexdigest():
        raise ValueError('Replay program changed')
    hashes = {}
    for name in NAMES:
        hashes[name], stats = measure(lab/name)
        if stats != expected[name]:
            raise ValueError('Raw RGB does not reproduce POINT for '+name)
    result = {'schema':1,'bytes_per_file':SIZE*31,'sha256':hashes,'points':expected}
    if report.exists() and json.loads(report.read_text()) != result:
        raise ValueError('The replay changed since the preceding verification')
    if not report.exists():
        with report.open('x') as out:
            json.dump(result,out,sort_keys=True,indent=2)
            out.write('\n')
    print('PASS 6 POINT rows matched, RGB independently verified. SHA256 in replay-check.json')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--check',action='store_true')
    p.add_argument('lab',type=Path)
    p.add_argument('original',type=Path,nargs='?')
    p.add_argument('--light-dir',type=Path)
    args = p.parse_args()
    if args.check != bool(args.original) or (args.check and args.light_dir):
        p.error('Use NEW_LAB [--light-dir DIR] or --check LAB MAIN_LAB/point-test.txt')
    if args.check:
        check(args.lab.resolve(strict=True),args.original.resolve(strict=True))
    else:
        build(args.lab.resolve(),(args.light_dir or HERE.parent/'next/light').resolve(strict=True))

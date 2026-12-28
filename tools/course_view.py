"""Reduce paired local roof sections to aggregate metrics and an offline viewer."""
import argparse
import base64
import hashlib
import json
import struct
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
PITCH = 1500/1.75
T = (np.arange(257)-128)*.005
X = (T+1)*PITCH
N = 4*128


def require(ok, label):
    if not ok:
        raise ValueError(f'Inconsistent roof data ({label})')


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read_lines(path):
    return [json.loads(txt) for txt in path.read_text().splitlines()]


def field(base, other):
    csv = base.with_suffix('.csv')
    with csv.open() as f:
        require(f.readline().strip() == f'roof-{1+other},4,128,216,33048,55296,35,1500,3500,1.75', 'layout')
        require(f.readline().strip() == 'phase,cut,y,t0,x0,z0,t1,x1,z1', 'axes')
    rows = np.loadtxt(csv, delimiter=',', skiprows=2)
    require(rows.shape[1] == 9 and np.isfinite(rows).all(), 'columns')
    ids = rows[:, 0]*128 + rows[:, 1]
    chunks = np.split(rows, np.flatnonzero(np.diff(ids))+1)
    require(len(chunks) == N, 'sections')
    z = np.empty((N, len(X)))
    for i, part in enumerate(chunks):
        phase, cut, y, a, ax, az, b, bx, bz = part.T
        require(np.all(phase == i//128) and np.all(cut == i%128), 'order')
        require(np.allclose(y, (i%128+(.819 if other else .431))*3500/128, atol=.0001), 'lateral')
        require(a[0] == 0 and abs(b[-1]-1500) < .003 and np.all(a < b)
                and np.max(np.abs(part[1:, 3:6]-part[:-1, 6:9])) < .003, 'continuity')
        require(np.all(az >= 0) and np.all(az <= 35.001) and 0 <= bz[-1] <= 35.001, 'height')
        # Exclude the folded outer rim. In this interval x is the original slope distance.
        region = (a < X[-1]+20) & (b > X[0]-20)
        u, v = ax[region], az[region]
        require(np.all(ax[region] == a[region]) and np.all(bx[region] == b[region])
                and np.all(np.diff(u) > 0) and u[0] <= X[0] and u[-1] >= X[-1], 'interior')
        z[i] = np.interp(X, u, v)
    return z, chunks


def metrics(base, other):
    z, chunks = field(base, other)
    stats = read_lines(base.parent/(base.name+'-build.jsonl'))
    rays = read_lines(base.parent/(base.name+'-rays.jsonl'))
    require(len(stats) == 4 and len(rays) == 2, 'passes')
    for i, phase in enumerate(stats):
        require(phase['phase'] == i and phase['seams'] == 5063 and 0 < phase['peak_mm'] <= 35.001
                and phase['segments'] == sum(map(len, chunks[i*128:i*128+128])), 'mesh')
    centre = 56 if other else 70
    for side, r in zip((-centre, centre), rays):
        require(r['angle'] == side and r['steps'] == 32 and r['rays_per_angle'] == N*384
                and 0 <= r['over10'] <= r['over1'] <= r['changes'] == N*384*32
                and 0 <= r['multi_hit_center'] <= N*384, 'sweep')
    total = {k: sum(row[k] for row in rays) for k in ('changes', 'over1', 'over10', 'multi_hit_center')}
    nose = z[:, (.16 <= T) & (T <= .30)].mean()
    seat = z[:, (.43 <= T) & (T <= .64)].mean()
    info = dict(phases=stats, sweeps=rays, totals=total, shoulder_mm=round(float(nose), 4),
                seat_mm=round(float(seat), 4), contrast_mm=round(float(nose-seat), 4))
    return z, info


def analyse(folder, versions, heightmap):
    data = dict(vertices=33048, triangles=55296, pitch_mm=round(PITCH, 5), samples=N*len(T),
                height_sha256=sha(heightmap), mesh_sha256=sha(ROOT/'next/surfaces/stone_mesh.h'),
                probes={k:sha(ROOT/'tests'/k) for k in ('course_section.c','course_rays.c')})
    for name, bench in zip(('control', 'candidate'), versions):
        fixture = json.loads(bench.read_text())
        data[name] = fixture['candidate']
        data[name+'_depth'] = fixture['fixtures']['roof']['local_depth']
    require(data['control'] != data['candidate']
            and data['candidate'] == sha(ROOT/'dist/gfx_roma01.dll'), 'build')
    packed = []
    for other, label in enumerate(('main', 'other')):
        old, before = metrics(folder/('132-'+label), other)
        new, after = metrics(folder/('133-'+label), other)
        delta = new-old
        require([p['projected'] for p in before['phases']] == [p['projected'] for p in after['phases']], 'rim')
        data[label] = dict(before=before, after=after,
                           mean_abs_mm=round(float(np.abs(delta).mean()), 5),
                           higher_mm=round(float(delta.max()), 5), lower_mm=round(float(delta.min()), 5),
                           over1=int((np.abs(delta)>1).sum()), over5=int((np.abs(delta)>5).sum()))
        if not other:
            packed = [base64.b64encode(np.rint(v*100).astype('<u2').tobytes()).decode() for v in (old,new)]
    return data, packed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('folder', type=Path)
    parser.add_argument('map', type=Path)
    parser.add_argument('bundle', type=Path)
    parser.add_argument('viewer', type=Path)
    args = parser.parse_args()
    require(args.viewer.suffix == '.html' and not args.viewer.resolve().is_relative_to(ROOT), 'private output')
    versions = [ROOT/'docs'/f'bench-{n}.json' for n in (16,17)]
    data, fields = analyse(args.folder, versions, args.map)
    # Keep the compressed colour mip and geometry samples inside the local viewer.
    name = 'fc1f7b74.tex'
    pack = json.loads((args.bundle/'pack.json').read_text())
    path = args.bundle/'gfx_r01'/name
    require(sha(path) == pack['files'][name]['result']
            and sha(args.bundle/'dist/gfx_roma01.dll') == data['candidate'], 'colour')
    raw = path.read_bytes()
    require(struct.unpack_from('<4sII4sI', raw) == (b'HD01', 2048, 2048, b'DXT1', 12)
            and len(raw) == 2796236, 'BC1')
    data['colour_sha256'] = sha(path)
    offset = 20 + 2048*1024
    bc1 = base64.b64encode(raw[offset:offset+1024*512]).decode()
    template = (ROOT/'tools/course_view.html').read_text()
    html = template.replace('@@DATA@@', json.dumps(dict(info=data, fields=fields, bc1=bc1), allow_nan=False))
    args.viewer.write_text(html)
    print(json.dumps(data, indent=2, allow_nan=False))


if __name__ == '__main__':
    main()

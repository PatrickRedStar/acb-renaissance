"""Summarize paired Trim 02 camera paths. Emit aggregate numbers only."""
import argparse
import json
import math
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import lab_suite

GRID = {152: (19, 31920, 54872), 126: (21, 31878, 55566),
        289: (13, 30345, 48841), 375: (12, 34125, 54000), 363: (12, 33033, 52272)}


def verify(ok):
    if not ok:
        raise ValueError('Missing or inconsistent Trim 02 measurement')


def read_cuts(lines):
    verify(len(lines) == 7)
    for (count, (div, vertices, faces)), row in zip(GRID.items(), lines[:5]):
        verify(row == f'mesh {count} div {div} vertices {vertices} tris {faces}')
    result = []
    for scale, row in zip(('1.0', '0.5'), lines[5:]):
        match = re.fullmatch(r'0 4 (\d\.\d) N25 open(\d+) match(\d+) split(\d+) peak4\.00 '
                             r'>2mm([0-9.]+) slope([0-9.]+)/([0-9.]+)/([0-9.]+) '
                             r'tilt([0-9.]+)/([0-9.]+)', row)
        verify(match and match[1] == scale)
        a, b, c = map(int, match.groups()[1:4])
        high, p95, p99, peak, light, max_light = map(float, match.groups()[4:])
        verify(min(a, b, c) > 0 and 0 < high < 100 and 0 < p95 <= p99 < 12 and
               p99 <= peak < 35 and 0 < light <= max_light < 90)
        result.append(dict(scale=float(scale), cases=25, open=a, shared=b, split=c,
                           above_2mm_percent=high, slope_p95_deg=p95, slope_p99_deg=p99,
                           slope_max_deg=peak, light_p99_deg=light, light_max_deg=max_light))
    return result


def compare(lines):
    verify(len(lines) == 16)
    records = {}
    for line in lines:
        r = json.loads(line)
        faces, angle = r['faces'], r['angle_deg']
        key = (faces, r['direction'], angle, r['raw_control'])
        verify(key not in records and faces in (152, 126) and r['triangles'] == GRID[faces][2])
        rays = 33 * 4096
        step, p99 = r['step_peak_mm'], r['step_p99_mm']
        sign = 1 if angle > 0 else -1
        verify(abs(angle) == 70 and r['mm'] == 4 and r['rays'] == rays and
               (r['from_deg'], r['to_deg'], r['steps']) == (sign*66, sign*74, 32) and
               r['changes'] == rays*32 and 0 < p99 <= step < 1 and
               all(r[k] == 0 for k in ('flat_shift_mm', 'flat_occluded', 'occluded',
                                       'path_occluded', 'over_1mm')))
        n = r['wall_over_1mm']
        verify(type(n) is int and rays/4 < n <= rays and math.isfinite(step))
        records[key] = (step, p99, n)
    result = []
    for faces in (152, 126):
        for axis in ('U', 'V'):
            for angle in (-70, 70):
                raw, out = (records[(faces, axis, angle, i)] for i in (1, 0))
                verify(out[0] < min(.4, raw[0]) and out[1] <= raw[1] and out[2] >= .95*raw[2])
                result.append(dict(faces=faces, axis=axis, center_deg=angle,
                                   raw_peak_mm=raw[0], peak_mm=out[0],
                                   raw_p99_mm=raw[1], p99_mm=out[1],
                                   raw_above_1mm=raw[2], above_1mm=out[2]))
    return dict(rays_per_path=rays, steps_per_path=32, step_degrees=.25,
                changes_per_version=rays*32*len(result), paths=result)


def report(folder, dist):
    candidate = lab_suite.check(folder, dist)
    suite = json.loads((folder/'suite.json').read_text())
    verify(suite['candidate'] == candidate and list(suite['fixtures']) == list(lab_suite.FIXTURES))
    for name in ('rtrim', 'rtrimc'):
        info = lab_suite.interpret(name, (folder/f'{name}-test.txt').read_text())
        verify(info == suite['fixtures'][name] and info['local_depth']['cut_um'] == 1000)
    cuts = read_cuts((folder/'rtrim_cornice.txt').read_text().splitlines())
    movement = compare((folder/'rtrim_front_angles.txt').read_text().splitlines())
    return dict(candidate=candidate, normal='a1afe833', color='c28cbda0',
                geometry=cuts, motion=movement)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('folder', type=Path)
    cli.add_argument('--dist', type=Path, default=HERE.parent/'dist')
    opts = cli.parse_args()
    print(json.dumps(report(opts.folder.resolve(), opts.dist.resolve()), indent=2, allow_nan=False))

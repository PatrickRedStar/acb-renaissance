"""Compare two complete readbacks of the same point-light motion schedule.

Counts sum pixel observations over frames (lit), transitions (ge) or
overlapping triples (aba). Peak is a maximum. Deltas are next minus base.
Keep brightness and coverage separate from the temporal counters.
"""
import argparse
from hashlib import sha256
from itertools import product
import json
from pathlib import Path
import re

W, H = 640, 360
OFFSETS = (0, 12750, 25400, 54200, 72000, 93650)
MODES = ('open', 'fixed', 'moving')
DEPTHS, RATES, SOURCES = (4, 10), (30, 60, 144), ('lamp', 'fire')
FIELDS = ('rgb', 'lit', 'ge8', 'ge16', 'peak', 'aba8', 'aba16')
COMMON = ('atmos.c', 'test.c', 'waft_gpu.py', 'waft_point.c', 'waft_point.py', 'waft_code.h')
INPUTS = {*COMMON, 'waft.h', 'waft_math.h', 'point.exe'}
NUM = r'(0|[1-9][0-9]{0,11})'
METRICS = re.compile(' '.join(f'{name}={NUM}' for name in FIELDS))
SCENE = re.compile(r'([a-z-]+) draws=([01]) upper='+NUM+' lower='+NUM+' rgb_delta='+','.join([NUM]*3))


class Invalid(ValueError):
    """Fixed diagnostic messages that do not echo private laboratory data."""


def check(ok, message):
    if not ok:
        raise Invalid(message)


def verify_scenes(lines):
    names = ('open', 'blocked-source', 'foreground', 'half-source', 'day', 'stale', 'repeat')
    scenes = {}
    for name, line in zip(names, lines):
        match = SCENE.fullmatch(line)
        check(match and match[1] == name, 'Missing atmosphere control')
        draws, top, bottom, r, g, b = map(int, match.groups()[1:])
        pixels = top + bottom
        check(draws == int(name not in ('day', 'stale')) and top <= 150*W and bottom <= (H-150)*W
              and r <= pixels*231 and g <= pixels*216 and b <= pixels*198 and r+g+b >= pixels,
              'Invalid atmosphere control')
        scenes[name] = (top, bottom, r, g, b)
    top, bottom, r, g, b = scenes['open']
    check(top > 40 and bottom > 40 and r > g > b > 0 and scenes['repeat'] == scenes['open']
          and all(not any(scenes[key]) for key in ('blocked-source', 'day', 'stale'))
          and scenes['foreground'][:2] == (0, bottom)
          and 3*r < 10*scenes['half-source'][2] < 7*r, 'Failed atmosphere control')


def verify_row(row):
    frames, lit, rgb, peak = (row[k] for k in ('frames', 'lit', 'rgb', 'peak'))
    pixels = W*H - (24 if row['z'] == 4 else 12)**2
    # The moving panel fully occludes the source on the final sample.
    moving = row['mode'] == 'moving'
    check(0 < lit <= pixels*(frames-moving) and lit <= rgb <= 645*lit
          and int(moving) <= peak <= min(rgb, 231),
          'Impossible coverage, brightness or peak')
    # A lit sample can contribute to at most two transitions. Each threshold
    # crossing costs at least that much total signal in its two endpoints.
    check(row['ge16'] <= row['ge8'] <= min(2*lit, pixels*(frames-1))
          and 8*(row['ge8']+row['ge16']) <= 2*rgb
          and row['aba16'] <= row['aba8'] <= pixels*(frames-2), 'Impossible event count')
    for threshold in (8, 16):
        ge, aba = row[f'ge{threshold}'], row[f'aba{threshold}']
        # Every ABA uses two adjacent crossings, possibly sharing an endpoint
        # with another ABA. A run of n crossings admits at most n-1 triples.
        check((ge > 0) == (peak >= threshold) and aba <= max(0, ge-1),
              'Inconsistent threshold, peak or triple')


def parse(lines, holdout=False, start_ms=None):
    if start_ms is None:
        start_ms = 51500 if holdout else 37000
    check(type(start_ms) is int and 0 <= start_ms <= 0xffffffff-OFFSETS[-1]-1000, 'Invalid start')
    check(len(lines) == 7+216+2 and lines[-1] == 'PASS', 'Incomplete point run')
    verify_scenes(lines[:7])
    angles = ('33.75', '123.75') if holdout else ('0.00', '67.50')
    rows = []
    schedule = product(range(2), DEPTHS, range(len(OFFSETS)), RATES, MODES)
    for i, (fire, z, k, hz, mode) in enumerate(schedule, 7):
        start, deg, frames = start_ms+OFFSETS[k], angles[k%2], hz+1
        prefix = (f'POINT fire={fire} z={z} hz={hz} start={start} deg={deg} '
                  f'mode={mode} frames={frames} ')
        check(lines[i].startswith(prefix), f'Unexpected point schedule on line {i+1}')
        match = METRICS.fullmatch(lines[i], len(prefix))
        check(match, f'Invalid metrics on line {i+1}')
        row = dict(zip(FIELDS, map(int, match.groups())))
        row.update(source=SOURCES[fire], z=z, hz=hz, mode=mode, frames=frames)
        verify_row(row)
        rows.append(row)
    count = sum(r['frames'] for r in rows)
    check(lines[-2] == f'POINTS holdout={int(holdout)} base={start_ms} rows={len(rows)} frames={count} day=12',
          'Incorrect point totals or schedule')
    return rows


def distinct(pairs):
    values = dict(pairs)
    check(len(values) == len(pairs), 'Duplicate manifest field')
    return values


def read_lab(lab, holdout):
    lab = Path(lab)
    manifest = json.loads((lab/'point-inputs.json').read_text(encoding='ascii'), object_pairs_hook=distinct)
    check(type(manifest) is dict and type(manifest.get('schema')) is int and manifest['schema'] == 1
          and manifest.get('holdout') is holdout and type(manifest.get('start_ms')) is int,
          'Invalid manifest or wrong holdout')
    hashes = manifest.get('sha256')
    check(type(hashes) is dict and set(hashes) == INPUTS
          and all(type(h) is str and re.fullmatch('[a-f0-9]{64}', h) for h in hashes.values()),
          'Missing or invalid input hashes')
    exe = (lab/'point.exe').read_bytes()
    check(exe and sha256(exe).hexdigest() == hashes['point.exe'], 'Executable hash mismatch')
    lines = (lab/'point-test.txt').read_text(encoding='ascii').splitlines()
    return hashes, manifest['start_ms'], parse(lines, holdout, manifest['start_ms'])


def totals(pairs):
    frames = sum(a['frames'] for a, _ in pairs)
    out = dict(cases=len(pairs), frames=frames, transitions=frames-len(pairs), triples=frames-2*len(pairs))
    for key in FIELDS:
        aggregate = max if key == 'peak' else sum
        a, b = (aggregate(item[side][key] for item in pairs) for side in (0, 1))
        out[key] = [a, b, b-a]
    return out


def summarize(base_lab, next_lab, holdout=False):
    a, start, base = read_lab(base_lab, holdout)
    b, start_b, candidate = read_lab(next_lab, holdout)
    check(start == start_b and all(a[k] == b[k] for k in COMMON), 'Incompatible schedules or fixture sources')
    # Parsing validates the exact same ordered cross product in both labs.
    pairs = list(zip(base, candidate))
    modes = {}
    for mode in MODES:
        part = [(x, y) for x, y in pairs if x['mode'] == mode]
        report = totals(part)
        for key, values in [('z', DEPTHS), ('hz', RATES), ('source', SOURCES)]:
            report['by_'+key] = {str(v): totals([p for p in part if p[0][key] == v]) for v in values}
        report['groups'] = [
            dict(source=src, z=z, hz=hz, **totals([p for p in part if
                 (p[0]['source'], p[0]['z'], p[0]['hz']) == (src, z, hz)]))
            for src, z, hz in product(SOURCES, DEPTHS, RATES)]
        modes[mode] = report
    return dict(schema=1, width=W, height=H, holdout=holdout, start_ms=start,
                base_sha256=a['point.exe'], next_sha256=b['point.exe'],
                cases=len(pairs), frames=sum(x['frames'] for x in base),
                columns=['base', 'next', 'next_minus_base'], modes=modes)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('base_lab', type=Path)
    parser.add_argument('next_lab', type=Path)
    parser.add_argument('--holdout', action='store_true')
    args = parser.parse_args()
    try:
        result = summarize(args.base_lab, args.next_lab, args.holdout)
    except Invalid as exc:
        parser.error(str(exc))
    except (OSError, ValueError, RecursionError):
        parser.error('Unreadable or malformed laboratory data')
    print(json.dumps(result, allow_nan=False, separators=(',', ':')))

#!/usr/bin/env python3
"""Summarize the five-frame D3D9 plane fixture from its local metadata only."""
import argparse
import json
import math
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pack_matrix as m


PATHS = ('near', 'mid', 'mip')
SAMPLES = 3 * 256 * 256
THRESHOLD = 8
FIELDS = {'diffuse', 'normal', 'path', 'samples', 'base', 'trial',
          'added', 'removed', 'repeat_changed'}


def integer(value, maximum, minimum=0):
    m.check(type(value) is int and minimum <= value <= maximum, 'Invalid integer metric')
    return value


def unique(pairs):
    result = {}
    for key, value in pairs:
        m.check(key not in result, 'Duplicate JSON field')
        result[key] = value
    return result


def parse(text):
    obj = json.loads(text, object_pairs_hook=unique)
    m.check(isinstance(obj, dict), 'Expected a JSON object')
    return obj


def read(path):
    m.check(not path.is_symlink() and path.is_file(), 'Missing or unsafe ' + path.name)
    return path.read_text(encoding='utf-8')


def validate_distribution(values):
    m.check(isinstance(values, list) and len(values) == 3, 'Expected [count,sum,peak]')
    count = integer(values[0], SAMPLES)
    total = integer(values[1], 255*SAMPLES)
    peak = integer(values[2], 255)
    m.check((count > 0) == (peak >= THRESHOLD), 'Event count contradicts peak')
    # One sample attains the peak. All non-events, including nonzero
    # amplitudes below eight, still contribute to the total.
    low = peak + max(0, count-1)*THRESHOLD
    high = count*peak + (SAMPLES-count)*min(THRESHOLD-1, peak)
    m.check(low <= total <= high, 'Impossible amplitude sum')


def validate_row(r, pair, path):
    m.check(set(r) == FIELDS and r['path'] == path, 'Wrong motion path or fields')
    m.check(all(r[k] == pair[k] for k in ('diffuse', 'normal')), 'Wrong motion pair or order')
    integer(r['samples'], SAMPLES, SAMPLES)
    integer(r['repeat_changed'], 0)
    validate_distribution(r['base'])
    validate_distribution(r['trial'])
    before, after = r['base'][0], r['trial'][0]
    add = integer(r['added'], min(after, SAMPLES-before))
    remove = integer(r['removed'], min(before, SAMPLES-after))
    m.check(after-before == add-remove, 'Inconsistent event overlap')


def validate_case(pair, case, verified, manifest):
    integer(pair['frames'], sys.maxsize)
    m.check(re.fullmatch('[a-z][a-z0-9_]{0,31}', pair['kind']) and
            verified['kind'] == pair['kind'] and verified['observed'] is bool(pair['frames']),
            'Material metadata mismatch')
    for role in ('diffuse', 'normal'):
        key = pair[role]
        m.check(case[role]['key'] == key == verified[role], 'Pair order mismatch')
        item = manifest[key+'.tex']
        for field, tag in [('source', 'original_sha256'), ('result', 'overlay_sha256')]:
            m.check(re.fullmatch('[0-9a-f]{64}', item[field]) and item[field] == case[role][tag],
                    'Input digest mismatch')
        m.check(item['source'] != item['result'], 'Unchanged input')
    tail = integer(case['tail'], 14, 1)
    integer(verified['tail_mip'], tail, tail)
    integer(verified['pixels'], 512**2, 512**2)
    for field in ('alpha_changed', 'far_changed', 'repeat_changed'):
        integer(verified[field], 0)
    for field in ('color_changed', 'xy_changed', 'lit_changed'):
        integer(verified[field], 512**2, 1)
    peak = integer(verified['peak'], 255, 1)
    mae = verified['lit_rgb_mae']
    m.check(type(mae) in (float, int) and math.isfinite(mae) and 0 < mae <= peak,
            'Invalid verified color difference')


def batch_report(folder, pairs, manifest, cross=False):
    m.check(folder.is_dir() and not folder.is_symlink(), 'Missing or unsafe batch')
    inputs = parse(read(folder/'inputs.json'))
    report = parse(read(folder/'verified.json'))
    lines = read(folder/('cross.jsonl' if cross else 'motion.jsonl')).splitlines()
    n = len(pairs)
    m.check(inputs['private'] is True and inputs['side'] == 512, 'Wrong fixture')
    probes = integer(report['probes'], 3072*n, 3072*n)
    fixed = report['fixed_BGRA']
    m.check(isinstance(fixed, list) and len(fixed) == 4, 'Invalid probe counters')
    for value in fixed:
        integer(value, probes)
    m.check(len(inputs['cases']) == len(report['rows']) == n and len(lines) == len(PATHS)*n,
            'Missing or extra measurements')
    for i, pair in enumerate(pairs):
        validate_case(pair, inputs['cases'][i], report['rows'][i], manifest)
        for j, path in enumerate(PATHS):
            slot = len(PATHS)*i+j
            try:
                row = parse(lines[slot])
                validate_row(row, pair, path)
            except (TypeError, KeyError, ValueError) as err:
                raise ValueError(f'Invalid motion row {slot+1} ({path}): {err}') from err
            yield dict(row, kind=pair['kind'], seen=bool(pair['frames']))


def totals(rows):
    samples = len(rows)*SAMPLES

    def distribution(name):
        count = sum(r[name][0] for r in rows)
        total = sum(r[name][1] for r in rows)
        peak = max(r[name][2] for r in rows)
        return dict(count=count, sum=total, peak=peak, mean=total/samples,
                    events_per_million=count*1_000_000/samples)

    def delta(r):
        return r['trial'][0]-r['base'][0]

    added = sum(r['added'] for r in rows)
    removed = sum(r['removed'] for r in rows)
    ranked = sorted((r for r in rows if delta(r) > 0),
                    key=lambda r: (-delta(r), -r['added'], r['diffuse']))
    top = [dict(diffuse=r['diffuse'], normal=r['normal'], kind=r['kind'], seen=r['seen'],
                base_count=r['base'][0], trial_count=r['trial'][0], delta_count=delta(r),
                added=r['added'], removed=r['removed'],
                added_per_million=r['added']*1_000_000/SAMPLES) for r in ranked[:10]]
    return dict(pairs=len(rows), samples=samples, base=distribution('base'),
                trial=distribution('trial'), added=added, removed=removed,
                delta_count=added-removed, added_per_million=added*1_000_000/samples,
                removed_per_million=removed*1_000_000/samples, repeat_changed=0, top_growth=top)


def summary(bundle, root, cross=False):
    # Reuse the matrix generator's exact observed-first ordering. No executable,
    # texture, game file or readback image is opened by this metadata check.
    parse(read(bundle/'materials.json'))
    manifest = parse(read(bundle/'pack.json'))['files']
    batches = list(m.batches(bundle))
    names = {f'batch-{i:02d}' for i in range(1, len(batches)+1)}
    m.check(root.is_dir() and not root.is_symlink() and
            {p.name for p in root.glob('batch-*')} == names, 'Unexpected or missing batches')
    rows = {path: [] for path in PATHS}
    for i, pairs in enumerate(batches, 1):
        try:
            for row in batch_report(root/f'batch-{i:02d}', pairs, manifest, cross):
                rows[row['path']].append(row)
        except (KeyError, TypeError, ValueError) as err:
            raise ValueError(f'Invalid batch {i:02d}: {err}') from err
    return dict(schema=1, scene='D3D9 offset crop and perpendicular pan' if cross else 'D3D9 fixed plane', batches=len(batches),
                pairs=len(rows['near']), seen=sum(r['seen'] for r in rows['near']),
                frames=5, triples=3, threshold=THRESHOLD,
                paths={path: totals(group) for path, group in rows.items()})


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('bundle', type=Path)
    cli.add_argument('matrix_dir', type=Path)
    cli.add_argument('--cross',action='store_true',help='Use the independent offset crop')
    args = cli.parse_args()
    try:
        print(json.dumps(summary(args.bundle, args.matrix_dir, args.cross), allow_nan=False, indent=2))
    except (KeyError, TypeError, ValueError, OSError, OverflowError) as exc:
        cli.error(str(exc))

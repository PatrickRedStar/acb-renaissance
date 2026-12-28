"""Validate the four-way temporal readback and summarize coincidence counts.

The four bits represent the original, color-only, normal-only and complete
candidate renders, in that order. A match is at the same pixel and triple.
It does not establish a cause. No image, game asset or binary is opened.
"""
from itertools import product
import json
from pathlib import Path
import re

VIEWS = ('motion', 'cross', 'test')
PATHS = ('near', 'mid', 'mip')
MIXES = ('base', 'color', 'normal', 'trial')
SAMPLES, THRESHOLD = 3*256*256, 8
KEY = re.compile('[0-9a-f]{8}')
COMMON = {'diffuse', 'normal', 'path', 'samples', 'repeat_changed'}
OLD = COMMON | {'base', 'trial', 'added', 'removed'}
NEW = COMMON | {'view', 'stats', 'bins'}


def check(condition, message):
    if not condition:
        raise ValueError(message)


def unique(items):
    result = dict(items)
    check(len(items) == len(result), 'Duplicate JSON field')
    return result


def read(folder, name):
    check(isinstance(folder, Path) and folder.is_dir() and not folder.is_symlink(),
          'Missing or unsafe batch')
    path = folder / name
    check(path.is_file() and not path.is_symlink(), 'Missing or unsafe '+name)
    rows = []
    for line in path.read_text(encoding='ascii').splitlines():
        try:
            row = json.loads(line, object_pairs_hook=unique)
        except (ValueError, RecursionError):
            raise ValueError(f'Invalid JSON in {name} row {len(rows)+1}') from None
        check(type(row) is dict, 'Expected a JSON object in '+name)
        rows.append(row)
    check(rows, 'Empty '+name)
    return rows


def pair_key(pair):
    check(type(pair) in (list, tuple) and len(pair) == 2 and pair[0] != pair[1]
          and all(type(k) is str and KEY.fullmatch(k) for k in pair), 'Invalid texture keys')
    return tuple(pair)


def integer(value, maximum):
    check(type(value) is int and 0 <= value <= maximum, 'Invalid integer counter')
    return value


def distribution(stat):
    check(type(stat) is list and len(stat) == 3, 'Expected count, sum and peak')
    count, total, peak = stat
    integer(count, SAMPLES)
    integer(total, 255*SAMPLES)
    integer(peak, 255)
    check((count > 0) == (peak >= THRESHOLD), 'Event count contradicts peak')
    # One sample attains the peak. The full sum also includes non-events.
    low = peak + max(0, count-1)*THRESHOLD
    high = count*peak + (SAMPLES-count)*min(THRESHOLD-1, peak)
    check(low <= total <= high, 'Impossible amplitude sum')


def common(row, fields):
    check(type(row) is dict and set(row) == fields and row['path'] in PATHS, 'Invalid row fields or path')
    check(integer(row['samples'], SAMPLES) == SAMPLES, 'Wrong sample count')
    integer(row['repeat_changed'], 0)
    return pair_key((row['diffuse'], row['normal']))


def old_batch(folder):
    """Validate both entire reference tables, including unselected pairs."""
    index, order = {}, None
    for view in VIEWS[:2]:
        rows = read(folder, view+'.jsonl')
        check(len(rows) % len(PATHS) == 0, 'Truncated reference table')
        pairs = []
        for i, row in enumerate(rows):
            pair = common(row, OLD)
            if i % len(PATHS) == 0:
                pairs.append(pair)
            path = PATHS[i % len(PATHS)]
            key = pair, view, path
            check(pair == pairs[-1] and row['path'] == path and key not in index,
                  'Duplicate or out-of-order reference measurement')
            distribution(row['base'])
            distribution(row['trial'])
            before, after = row['base'][0], row['trial'][0]
            added = integer(row['added'], min(after, SAMPLES-before))
            removed = integer(row['removed'], min(before, SAMPLES-after))
            check(after-before == added-removed, 'Inconsistent reference overlap')
            index[key] = row
        check(order is None or order == pairs, 'Reference pair lists differ')
        order = pairs
    return index


def checked(row):
    pair = common(row, NEW)
    check(row['view'] in VIEWS, 'Unknown view')
    stats, bins = row['stats'], row['bins']
    check(type(stats) is list and len(stats) == 4, 'Expected four mixes')
    check(type(bins) is list and len(bins) == 16, 'Expected sixteen bins')
    check(sum(integer(v, SAMPLES) for v in bins) == SAMPLES, 'Incomplete condition histogram')
    for bit, stat in enumerate(stats):
        distribution(stat)
        check(stat[0] == sum(n for i, n in enumerate(bins) if i & (1 << bit)),
              'Condition histogram disagrees with event count')
    return pair, row['view'], row['path']


def validate(folder, pairs, reference=None):
    """Return checked rows in pair/view/path order.

    Reference can be one previous batch or a mapping from texture pairs to
    their original batches. A subset may have its own ordering. None checks
    internal consistency alone, for a candidate with no previous readback.
    """
    check(type(pairs) in (list, tuple) and pairs, 'Expected ordered nonempty pairs')
    pairs = [pair_key(p) for p in pairs]
    check(len(set(pairs)) == len(pairs), 'Duplicate requested pair')
    check(reference is None or isinstance(reference, (Path, dict)), 'Invalid reference')
    rows = read(folder, 'mix.jsonl')
    check(len(rows) == len(pairs)*len(VIEWS)*len(PATHS), 'Incomplete or extra mixed rows')
    batches = {}
    for i, (row, key) in enumerate(zip(rows, product(pairs, VIEWS, PATHS)), 1):
        try:
            check(checked(row) == key, 'Duplicate or out-of-order mixed measurement')
            pair, view, _ = key
            if reference is None or view == 'test':
                continue
            src = reference.get(pair) if isinstance(reference, dict) else reference
            check(isinstance(src, Path), 'Missing batch for requested pair')
            if src not in batches:
                batches[src] = old_batch(src)
            old = batches[src].get(key)
            check(old is not None, 'Missing reference measurement')
            bins = row['bins']
            check(row['stats'][0] == old['base'] and row['stats'][3] == old['trial']
                  and sum(bins[8::2]) == old['added'] and sum(bins[1:8:2]) == old['removed']
                  and row['repeat_changed'] == old['repeat_changed'], 'Reference mismatch')
        except ValueError as exc:
            raise ValueError(f'Invalid mix row {i}: {exc}') from exc
    return rows


def totals(rows):
    bins = [sum(col) for col in zip(*(r['bins'] for r in rows))]
    added, removed = sum(bins[8::2]), sum(bins[1:8:2])
    result = dict(rows=len(rows), samples=SAMPLES*len(rows), bins=bins,
                  added=added, removed=removed, retained=sum(bins[9::2]),
                  new=dict(trial_only=bins[8], color_only=bins[10], normal_only=bins[12], both=bins[14]),
                  repeat_changed=0)
    for i, name in enumerate(MIXES):
        counts, sums, peaks = zip(*(r['stats'][i] for r in rows))
        count, total, peak = sum(counts), sum(sums), max(peaks)
        result[name] = dict(count=count, sum=total, peak=peak)
        base = result['base']
        result[name].update(delta_count=count-base['count'], delta_sum=total-base['sum'],
                            delta_peak=peak-base['peak'])
    return result


def summarize(rows):
    """Summarize one or several validated batches without exposing keys.

    Sums cover all amplitudes. Peak deltas compare group maxima. Conditions
    8, 10, 12 and 14 partition newly appearing events. The odd bins in
    9..15 are retained events, already above the threshold in the baseline.
    """
    rows = list(rows)
    check(rows, 'Missing mixed measurements')
    keys = {checked(row) for row in rows}
    pairs = {key[0] for key in keys}
    check(len(keys) == len(rows) == len(pairs)*len(VIEWS)*len(PATHS),
          'Duplicate or incomplete mixed sweep')

    def paths(group):
        return {p:totals([r for r in group if r['path'] == p]) for p in PATHS}

    views = {}
    for view in VIEWS:
        part = [r for r in rows if r['view'] == view]
        views[view] = dict(**totals(part), paths=paths(part))
    return dict(schema=1, pairs=len(pairs), threshold=THRESHOLD, total=totals(rows),
                paths=paths(rows), views=views)

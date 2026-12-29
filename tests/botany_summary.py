"""Compare complete D3D9 flower mask sweeps against the 3495b8b geometry.

A pulse is one pixel returning to its old occupancy after a single step.
Area sums pixel samples, whereas peak_area is one frame. Part masks overlap.
Vital counts describe removals separately and must never be added together.
"""
import argparse
from hashlib import sha256
from itertools import product
import json
from pathlib import Path
import re
from struct import pack, unpack
from typing import NamedTuple

BASE = '6ebb29034043123b591e16c0b387994113a130c2ff895a2ca71c4ad66305622d'
VS = 'd3f68aeab691fc15aec2cf0f4655c77bb337f8e85d56171bb98746481efa9522'
COMMON = ('botany_gpu.c', 'botany_lab.py', '6ee815b7.vs')
FILES = (*COMMON, 'botany.exe', 'dressing.h')
ROOTS = ('096eb110', '23183d17', 'd4ee091c', '2dc02112', '943d350f', 'a94c3104',
         '7b436921', '160bd109', '70255d17', '4eb3511c', '2e08c91c', 'b1494d1c')
HOLDOUT = ('47315d18', 'eb7c5117', 'ace5e505', '46a5fd00', 'd6cb491b', 'a761c917',
           'e3db3516', '6401050d', '8c9df910', 'fae9e105', '6a4a010d', '9dda651d')
OFFSETS = ((1, 3), (-3, 1), (-1, -3), (3, -1), (3, 1), (-1, 3), (-3, -1), (1, -3))
AXES, DETAILS = tuple(range(1, 9)), (100, 40)
COMPONENTS = ('stem', 'leaf', 'bloom')
MASKS = ('all', *COMPONENTS, 'no_stem', 'no_leaf', 'no_bloom')
HEADER = 'root,fork,axis,detail_pct,step,meters,fade,part,visible,gained,lost,top,pulses,exclusive,vital'
UINT = re.compile('0|[1-9][0-9]{0,4}')
ROWS, READS = 13260, 12870


class Invalid(ValueError):
    """Only fixed messages, with optional numeric line references."""


def check(ok, message):
    if not ok:
        raise Invalid(message)


def fp(x):
    return unpack('<f', pack('<f', x))[0]


def fade(step, detail):
    # Match the separate float32 operations in ndFade, including the stop.
    stop = 8 if detail == 100 else fp(5+4*fp(detail/100))
    t = min(1., fp((step/16)/(stop-4)))
    return fp(fp(t*t)*fp(3-2*t))


class Sample(NamedTuple):
    visible: int
    gained: int
    lost: int
    top: int
    pulses: int
    exclusive: int
    vital: int


def verify_step(r, history, part, buried):
    if not r.visible:
        if r.top != 640:
            return False
    elif buried or not (416 < r.top <= 560 and r.visible <= 192*(561-r.top)):
        return False
    if part not in COMPONENTS and (r.exclusive or r.vital):
        return False
    if not history:
        return not (r.gained or r.lost or r.pulses) and (r.visible or part != 'all')
    p = history[-1]
    if r.lost > p.visible or r.visible != p.visible+r.gained-r.lost:
        return False
    # In a binary mask ABA can only pair a previous gain with a loss,
    # or a previous loss with a gain. Bound each overlap in its own set.
    room = 192*(560-416)-p.visible
    lower = max(0, p.gained+r.lost-p.visible) + max(0, p.lost+r.gained-room)
    upper = min(p.gained, r.lost) + min(p.lost, r.gained)
    return r.gained <= room and lower <= r.pulses <= upper


def verify_parts(seq):
    full = seq['all'][-1]
    parts = {k:seq[k][-1] for k in COMPONENTS}
    # The full union and three leave-one-out unions come from the same
    # rasterized masks. Counts exclusive to one part are disjoint.
    if full.top != min(p.top for p in parts.values()):
        return False
    if sum(p.visible+p.exclusive for p in parts.values()) < 2*full.visible:
        return False
    for name, p in parts.items():
        other = [v for k, v in parts.items() if k != name]
        omit = seq['no_'+name][-1]
        if (p.visible + sum(q.exclusive for q in other) > full.visible
                or p.exclusive > p.visible or p.exclusive+omit.visible != full.visible
                or omit.top != min(q.top for q in other) or p.vital > full.pulses
                or full.pulses-p.vital > omit.pulses):
            return False
        # The ABA sets can differ only where removing this part changed
        # occupancy in at least one of the three samples.
        changed = 2*p.vital+omit.pulses-full.pulses
        if changed > sum(v.exclusive for v in seq[name][-3:]):
            return False
    return True


def measures(seq):
    return dict(near=seq[0].visible, area=sum(x.visible for x in seq),
                peak_area=max(x.visible for x in seq),
                peak_area_step=max(abs(x.gained-x.lost) for x in seq),
                peak_changed=max(x.gained+x.lost for x in seq),
                pulses=sum(x.pulses for x in seq), peak_pulses=max(x.pulses for x in seq),
                exclusive=sum(x.exclusive for x in seq), vital=sum(x.vital for x in seq),
                buried_step=max((i+1 for i, x in enumerate(seq) if x.visible), default=0),
                final_visible=seq[-1].visible)


def parse(lines, holdout=False):
    roots = HOLDOUT if holdout else ROOTS
    check(len(lines) == ROWS+1 and lines[0] == HEADER, 'Wrong CSV length or schema')
    sweeps, first = {}, {}
    idx = 0
    for (n, root), axis, detail in product(enumerate(roots), AXES, DETAILS):
        parts = MASKS if n == 0 and axis == 4 else ('all',)
        seq = {key:[] for key in parts}
        for step in range(65):
            f = fade(step, detail)
            prefix = f'{root},{1-n%2},{axis},{detail},{step},{4+step/16:.4f},{f:.8f},'
            for part in parts:
                idx += 1
                expected = prefix+part+','
                check(lines[idx].startswith(expected), f'Wrong sweep schedule on line {idx+1}')
                values = lines[idx][len(expected):].split(',')
                check(len(values) == 7 and all(UINT.fullmatch(v) for v in values),
                      f'Malformed mask on line {idx+1}')
                r = Sample(*map(int, values))
                check(verify_step(r, seq[part], part, f == 1), f'Inconsistent mask on line {idx+1}')
                seq[part].append(r)
                if step == 0:
                    if detail == 100:
                        first[part] = r
                    else:
                        check(first[part] == r, 'Near masks differ across detail levels')
            if len(parts) > 1:
                check(verify_parts(seq), f'Inconsistent component masks at line {idx+1}')
        for part in parts:
            sweeps[root, axis, detail, part] = measures(seq[part])
    check(idx == ROWS, 'Unexpected trailing measurements')
    return sweeps


def distinct(pairs):
    values = dict(pairs)
    check(len(values) == len(pairs), 'Duplicate manifest field')
    return values


def read_lab(lab, base, holdout=False):
    lab = Path(lab)
    meta = json.loads((lab/'botany-inputs.json').read_text(encoding='ascii'), object_pairs_hook=distinct)
    check(type(meta) is dict and type(meta.get('schema')) is int and meta['schema'] == 1,
          'Invalid input manifest')
    hashes = {}
    for key in FILES:
        content = (lab/key).read_bytes()
        check(content, 'Empty fixture input')
        hashes[key] = sha256(content).hexdigest()
    check(meta.get('sha256') == hashes and hashes['6ee815b7.vs'] == VS,
          'Mismatched fixture or shader digest')
    check(not base or hashes['dressing.h'] == BASE, 'Expected 3495b8b in BASE_LAB')
    status = (lab/'botany-test.txt').read_text(encoding='ascii').splitlines()
    # Both schedules use the same binary. Require agreement between its
    # completion marker and all 12 roots, even if both labs are mislabeled.
    prefix = 'BOTANY holdout=1' if holdout else 'BOTANY'
    check(status == [f'{prefix} roots=12 axes=8 rows={ROWS} reads={READS}', 'PASS'],
          'Incomplete botany run or wrong sweep mode')
    data = (lab/'botany.csv').read_bytes()
    hashes['csv'] = sha256(data).hexdigest()
    return hashes, parse(data.decode('ascii').splitlines(), holdout)


def totals(pairs):
    out = {'sweeps':len(pairs)}
    for key in pairs[0][0]:
        aggregate = max if key.startswith('peak_') or key == 'buried_step' else sum
        a, b = (aggregate(pair[side][key] for pair in pairs) for side in (0, 1))
        out[key] = [a, b, b-a]
    for key in ('area', 'near'):
        a, b = out[key][:2]
        out[key+'_pct_of_base'] = round(100*b/a, 4) if a else None
    out['pulses_per_1000_area'] = [round(1000*p/a, 5) if a else None
                                   for p, a in zip(out['pulses'][:2], out['area'])]
    out['pulses_lower'] = sum(a['pulses'] > b['pulses'] for a, b in pairs)
    out['pulses_higher'] = sum(a['pulses'] < b['pulses'] for a, b in pairs)
    return out


def summarize(base_lab, next_lab, holdout=False):
    selected = HOLDOUT if holdout else ROOTS
    a, left = read_lab(base_lab, True, holdout)
    b, right = read_lab(next_lab, False, holdout)
    check(all(a[k] == b[k] for k in COMMON), 'Incompatible fixture sources')
    check(left.keys() == right.keys(), 'Incompatible sweep schedules')

    def group(roots=selected, axes=AXES, details=DETAILS, part='all'):
        keys = product(roots, axes, details, (part,))
        return totals([(left[k], right[k]) for k in keys])

    # Original and rotated refer to the two four-axis families. Both are
    # shifted in holdout, where axis 1 is 11.25 degrees past ordinary axis 1.
    views = {'original':AXES[:4], 'rotated':AXES[4:]}
    shapes = {'fork':selected[::2], 'single':selected[1::2]}
    whole = group()
    whole.update(by_detail={str(d):group(details=[d]) for d in DETAILS},
                 by_view={k:group(axes=v) for k, v in views.items()},
                 by_shape={k:group(roots=v) for k, v in shapes.items()},
                 by_axis={str(i):group(axes=[i]) for i in AXES},
                 by_root={r:group(roots=[r]) for r in selected})
    whole['groups'] = [
        dict(view=v, shape=s, detail_pct=d, **group(shapes[s], views[v], [d]))
        for v, s, d in product(views, shapes, DETAILS)]
    parts = {p:dict(**group(selected[:1], [4], part=p),
                    by_detail={str(d):group(selected[:1], [4], [d], p) for d in DETAILS})
             for p in MASKS}
    return dict(schema=1, baseline='3495b8b', rows=ROWS, reads=READS, holdout=holdout,
                rotation_deg=11.25 if holdout else 0,
                offsets_xy_eighth_pixel=OFFSETS if holdout else ((0, 0),)*8,
                columns=['base', 'next', 'next_minus_base'],
                common_sha256={k:a[k] for k in COMMON},
                geometry_sha256=[a['dressing.h'], b['dressing.h']],
                exe_sha256=[a['botany.exe'], b['botany.exe']], csv_sha256=[a['csv'], b['csv']],
                whole=whole, components=dict(root=selected[0], axis=4, fork=True, masks=parts))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('base_lab', type=Path)
    parser.add_argument('next_lab', type=Path)
    parser.add_argument('--holdout', action='store_true',
                        help='Require the independent roots and shifted camera schedule in both labs')
    args = parser.parse_args()
    try:
        result = summarize(args.base_lab, args.next_lab, args.holdout)
    except Invalid as exc:
        parser.error(str(exc))
    except (OSError, ValueError, RecursionError):
        parser.error('Unreadable or malformed laboratory data')
    print(json.dumps(result, allow_nan=False, separators=(',', ':')))

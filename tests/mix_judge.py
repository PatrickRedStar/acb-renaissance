"""Compare complete four-way readbacks, selecting only on motion and cross.

All amplitudes contribute to sum. Peak is the largest individual amplitude.
Equality of measured statistics cannot establish byte equality of the maps.
The caller must validate input digests before comparing fixture results.
"""
from itertools import product
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mix_summary as mix

TRAIN = ('motion', 'cross')
HOLDOUT = 'test'
METRICS = ('count', 'sum', 'peak')


def index(rows):
    out, pairs = {}, {}
    for row in rows:
        key = mix.checked(row)
        mix.check(key not in out, 'Duplicate mixed measurement')
        out[key] = row
        pairs[key[0]] = None
    mix.check(pairs and len(out) == len(pairs)*len(mix.VIEWS)*len(mix.PATHS),
              'Missing pair or incomplete sweep')
    return out, list(pairs)


def delta(a, b):
    return [x-y for x, y in zip(a, b)]


def combine(cells):
    result = {}
    for name in ('y9', 'previous', 'candidate'):
        count, total, peak = zip(*(cell[name] for cell in cells))
        result[name] = [sum(count), sum(total), max(peak)]
    for name in ('previous', 'y9'):
        result['vs_'+name] = delta(result['candidate'], result[name])
    return result


def tally(cells):
    result = combine(cells)
    for name in ('previous', 'y9'):
        changes = [cell['vs_'+name] for cell in cells]
        result['pairs_vs_'+name] = {
            metric:dict(better=sum(x < 0 for x in col), worse=sum(x > 0 for x in col),
                        equal=sum(x == 0 for x in col))
            for metric, col in zip(METRICS, zip(*changes))}
    return result


def view(cells):
    return dict(**combine(list(cells.values())), paths=cells)


def admissible(paths):
    """No increase in any cell, at least one event fewer in this view."""
    return all(max(cell['vs_previous']) <= 0 for cell in paths.values()) and any(
        cell['vs_previous'][0] < 0 for cell in paths.values())


def select(training):
    """The decision function never receives the third view."""
    mix.check(set(training) == set(TRAIN), 'Expected only the two training views')
    return all(admissible(training[v]['paths']) for v in TRAIN)


def aggregate(items, name):
    group = [item['views'][name] for item in items]
    return dict(**tally(group), paths={p:tally([v['paths'][p] for v in group]) for p in mix.PATHS})


def compare(previous, candidate, *, preserve_near=True):
    """Return JSON-ready reports for the candidate pairs and a frozen subset.

    Each argument is a complete validated row list, possibly concatenated
    across batches. The candidate may contain a subset of previous pairs.
    Setting preserve_near=False permits a different finest mip. Its metrics
    remain subject to the same selection and holdout checks as other paths.
    """
    mix.check(type(preserve_near) is bool, 'Expected a boolean near policy')
    before, _ = index(previous)
    after, keys = index(candidate)
    items = []
    for pair in keys:
        views = {name:{} for name in mix.VIEWS}
        for v, p in product(mix.VIEWS, mix.PATHS):
            key = pair, v, p
            mix.check(key in before, 'Missing previous texture pair')
            old, new = before[key], after[key]
            y9, a, b = old['stats'][0], old['stats'][3], new['stats'][3]
            mix.check(y9 == new['stats'][0], 'Changed y9 baseline')
            if preserve_near and p == 'near':
                mix.check(old['stats'] == new['stats'] and old['bins'] == new['bins'],
                          'Changed near measurements')
            views[v][p] = dict(y9=y9, previous=a, candidate=b,
                               vs_previous=delta(b,a), vs_y9=delta(b,y9))
        by_view = {name:view(paths) for name, paths in views.items()}
        selected = select({v:by_view[v] for v in TRAIN})
        items.append(dict(diffuse=pair[0], normal=pair[1], views=by_view, selected=selected,
                          total=combine(list(by_view.values()))))

    # Never discard individual selected pairs in response to holdout results.
    # Require non-regression for every pair/path/metric and a strict event
    # reduction across the entire selected cohort on the third view.
    selected = [item for item in items if item['selected']]
    validation = dict(view=HOLDOUT, pairs=len(selected), passed=False)
    if selected:
        report = aggregate(selected, HOLDOUT)
        regressions = sum(any(max(path['vs_previous']) > 0 for path in
                              item['views'][HOLDOUT]['paths'].values()) for item in selected)
        validation.update(report=report, regressed_pairs=regressions,
                          passed=regressions == 0 and report['vs_previous'][0] < 0)
    return dict(schema=1, metrics=list(METRICS), training=list(TRAIN),
                preserve_near=preserve_near, pairs=len(items), selected=len(selected),
                total=tally([item['total'] for item in items]),
                views={name:aggregate(items, name) for name in mix.VIEWS},
                items=items, validation=validation)

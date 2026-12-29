"""Pair two verified D3D9 series by texture key. All deltas are candidate minus baseline.

The series fixture uses DXT5 for every measured transfer. Its initial mixed
requests, stale jobs and readback frames are not part of this comparison.
"""
import argparse
import json
import math
from pathlib import Path
from statistics import median
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import series_summary as series


ROLES = ('key', 'width', 'height', 'mips', 'uploaded_bytes', 'pair')
PHASES = ('create_system', 'create_default', 'lock', 'copy', 'unlock', 'update',
          'release_system', 'heap_free', 'other_foreground', 'critical_section_wait')


def require(ok):
    if not ok:
        raise ValueError('Expected two comparable, complete DXT5 series')


def validated(doc):
    # Reuse the same chain size, frame adjacency, VM and phase-sum checks.
    info = series.summary(doc)
    rows = doc['series']
    gpu = doc['gpu']
    require(type(doc['frames']) is int and type(gpu['groups']) is int)
    require(gpu['partial'] is False and not gpu.get('orphan_blocks', 0))
    require(doc.get('matched_frames', gpu['groups']) == gpu['groups'])
    require(gpu.get('counts', {'valid': gpu['groups']}) == {'valid': gpu['groups']})
    require(doc.get('format', 'DXT5') == 'DXT5')
    for row in rows:
        require(all(type(row[k]) is int for k in (*ROLES[1:], 'frame', 'affected_frame')))
        require(row.get('format', 'DXT5') == 'DXT5')
        require(row['gpu_ms'] > 0 and 0 < row['upload_ms'] <= row['interval_ms'] + .000001)
    # A GPU timestamp is for the group. In this fixture each series frame
    # must contain only one transfer. Never accept a shifted or shared span.
    require(isinstance(doc.get('spans'), list))
    spans = doc['spans']
    require(len(spans) == gpu['groups'] and len({s['frame'] for s in spans}) == len(spans))
    for seq, (r, s) in enumerate(zip(rows, spans[-len(rows):]), 10):
        require(s['frame'] == r['frame'] and s['first'] == s['last'] == seq)
        require(type(s['ns']) is int and s['ns'] > 0 and 3 <= s['delay'] <= 60)
        require(s['ns'] / 1e6 == r['gpu_ms'])
    if 'stage_off' in doc:
        off = doc['stage_off']
        require(type(off) is bool and doc['zero_create'] == doc['zero_release'] == (0 if off else 12))
        for i, row in enumerate(rows):
            p = row['phases_ms']
            require((p['create_system'] == 0) == (not off and i % 2 == 1))
            require((p['release_system'] == 0) == (not off and i % 2 == 0))
    return info


def paired(a, b):
    # A difference of medians is not the median change of the matched jobs.
    require(len(a) == len(b) > 0)
    d = [round(y-x, 6) for x, y in zip(a, b)]
    result = {}
    for name, values in [('baseline', a), ('candidate', b)]:
        result[name] = dict(series.stats(values), total=round(math.fsum(values), 6))
    result['delta'] = {k: round(result['candidate'][k]-result['baseline'][k], 6)
                       for k in ('median', 'peak', 'total')}
    result.update(paired_median_delta=round(median(d), 6),
                  lower=sum(x < 0 for x in d), equal=d.count(0), higher=sum(x > 0 for x in d))
    return result


def group(a, b, phases=PHASES):
    return dict(requests=len(a),
                times={k: paired([r[k] for r in a], [r[k] for r in b]) for k in series.METRICS},
                phases_ms={k: paired([r['phases_ms'][k] for r in a], [r['phases_ms'][k] for r in b])
                           for k in phases})


def positions(a, b, phases=PHASES):
    # First request can prepare the buffer, second may reuse it. Timing
    # alone cannot tell whether there was a hit. Group only by position.
    return {name: group(a[p::2], b[p::2], phases) for p, name in enumerate(('first', 'second'))}


def peak(rows):
    # Preserve the stages from one actual peak, not the sum of stage maxima.
    i, r = max(enumerate(rows), key=lambda x: x[1]['upload_ms'])
    return dict(key=r['key'], pair=r['pair'], repeat=i//2+1, position=i%2+1, frame=r['frame'],
                affected_frame=r['affected_frame'], **{k: r[k] for k in series.METRICS},
                phases_ms={k: r['phases_ms'][k] for k in PHASES})


def compare(baseline, candidate):
    try:
        left, right = validated(baseline), validated(candidate)
        switch = left['proxy_sha256'] == right['proxy_sha256']
        if switch:
            require(baseline.get('stage_off') is True and candidate.get('stage_off') is False)
        common = ('module_sha256', 'fixture_sha256', 'sbt', 'pairs', 'readback_levels',
                  'pixels_per_level', 'bytes_in_queue_tests', 'gpu_groups', 'addressable_bytes')
        require(all(left[k] == right[k] for k in common))
        a, b = baseline['series'], candidate['series']
        require(all(x[k] == y[k] for x, y in zip(a, b) for k in ROLES))
        report = dict(schema=1, mode='series', format='DXT5', delta_order='candidate_minus_baseline',
                      comparison='stage_off_to_on' if switch else 'proxy_revision',
                      baseline_proxy_sha256=left['proxy_sha256'], candidate_proxy_sha256=right['proxy_sha256'],
                      **{k: left[k] for k in common}, overall=group(a, b),
                      by_position=positions(a, b), layouts=[])
        for i, layout in enumerate(left['layouts']):
            x, y = a[i*6:i*6+6], b[i*6:i*6+6]
            info = {k: layout[k] for k in ('width', 'height', 'levels', 'bytes_each')}
            info.update(group(x, y), peak_upload=dict(baseline=peak(x), candidate=peak(y)))
            info['by_position'] = positions(x, y, ('create_system', 'lock', 'copy', 'update'))
            # The two positions share a queue, but upload on consecutive frames.
            # Keep their original order even when absolute frame IDs differ.
            info['repeats'] = [
                dict(pair=x[j]['pair'], upload_ms=dict(baseline=[r['upload_ms'] for r in x[j:j+2]],
                                                       candidate=[r['upload_ms'] for r in y[j:j+2]]))
                for j in (0, 2, 4)]
            report['layouts'].append(info)
        return report
    except (KeyError, TypeError, IndexError, AttributeError, OverflowError) as exc:
        raise ValueError('Invalid series structure') from exc


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('baseline', type=Path)
    parser.add_argument('candidate', type=Path)
    args = parser.parse_args()
    try:
        docs = [json.loads(p.read_text(encoding='utf-8')) for p in (args.baseline, args.candidate)]
        print(json.dumps(compare(*docs), indent=2, allow_nan=False))
    except (OSError, ValueError):
        parser.error('Expected verified matching series, with different proxies or stage-off vs stage-on')


if __name__ == '__main__':
    main()
